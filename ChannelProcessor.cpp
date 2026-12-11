#include "ChannelProcessor.h"

#include <algorithm>
#include <cmath>

namespace tape
{
namespace
{
constexpr double pi = 3.14159265358979323846;
constexpr double eqBandwidthOctaves = 1.3;

template <typename Number>
Number approach(Number current, Number target, double smoothing) noexcept
{
    const auto delta = target - current;
    return std::abs(delta) < 1.0e-7 ? target : static_cast<Number>(current + delta * smoothing);
}

float limit(float value, float low, float high, float fallback) noexcept
{
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

float softClip(float value) noexcept
{
    const auto excess = std::abs(value) - 1.0f;
    return excess <= 0.0f ? value : std::copysign(1.0f + excess / (1.0f + excess), value);
}
}

void ChannelTargets::store(const ChannelSettings& values) noexcept
{
    trim.store(values.trim, std::memory_order_relaxed);
    pan.store(values.pan, std::memory_order_relaxed);
    for (std::size_t i = 0; i < eqDb.size(); ++i)
        eqDb[i].store(values.eqDb[i], std::memory_order_relaxed);
}

ChannelSettings ChannelTargets::load() const noexcept
{
    ChannelSettings values;
    values.trim = trim.load(std::memory_order_relaxed);
    values.pan = pan.load(std::memory_order_relaxed);
    for (std::size_t i = 0; i < eqDb.size(); ++i)
        values.eqDb[i] = eqDb[i].load(std::memory_order_relaxed);
    return values;
}

void ChannelProcessor::Band::configure(float dB, int frequency, double rate, bool initialise) noexcept
{
    dB = frequency < 0.49 * rate ? limit(dB, -12.0f, 12.0f, 0.0f) : 0.0f;
    if (!initialise && dB == gain)
        return;
    gain = dB;
    target = {};
    if (gain != 0.0f)
    {
        // Convert octave bandwidth to Q at the analog prototype. The
        // resulting peaking filter keeps its center at the named frequency.
        const auto q = 1.0 / (2.0 * std::sinh(std::log(2.0) * eqBandwidthOctaves * 0.5));
        const auto omega = 2.0 * pi * frequency / rate;
        const auto alpha = std::sin(omega) / (2.0 * q);
        const auto a = std::pow(10.0, gain / 40.0);
        const auto a0 = 1.0 + alpha / a;
        const auto midpoint = -2.0 * std::cos(omega) / a0;
        target = { (1.0 + alpha * a) / a0, midpoint, (1.0 - alpha * a) / a0,
                   midpoint, (1.0 - alpha / a) / a0 };
    }
    if (initialise)
    {
        current = target;
        delay1 = {};
        delay2 = {};
    }
    active = gain != 0.0f || (!initialise && active);
    transitioning = !initialise && active;
}

Stereo ChannelProcessor::Band::process(Stereo signal, double smoothing) noexcept
{
    if (!active)
        return signal;

    if (transitioning)
    {
        current.b0 = approach(current.b0, target.b0, smoothing);
        current.b1 = approach(current.b1, target.b1, smoothing);
        current.b2 = approach(current.b2, target.b2, smoothing);
        current.a1 = approach(current.a1, target.a1, smoothing);
        current.a2 = approach(current.a2, target.a2, smoothing);
        transitioning = current.b0 != target.b0 || current.b1 != target.b1 || current.b2 != target.b2
                        || current.a1 != target.a1 || current.a2 != target.a2;
        if (!transitioning && gain == 0.0f)
        {
            active = false;
            delay1 = {};
            delay2 = {};
            return signal;
        }
    }
    for (std::size_t side = 0; side < signal.size(); ++side)
    {
        const auto input = static_cast<double>(signal[side]);
        const auto output = current.b0 * input + delay1[side];
        delay1[side] = current.b1 * input - current.a1 * output + delay2[side];
        delay2[side] = current.b2 * input - current.a2 * output;
        if (std::abs(delay1[side]) < 1.0e-25)
            delay1[side] = 0.0;
        if (std::abs(delay2[side]) < 1.0e-25)
            delay2[side] = 0.0;
        signal[side] = static_cast<float>(output);
    }
    return signal;
}

void ChannelProcessor::configure(const ChannelSettings& settings, double sampleRate) noexcept
{
    const auto effectiveRate = sampleRate > 0.0 ? sampleRate : projectRate;
    const bool initialise = rate != effectiveRate;
    if (initialise)
    {
        rate = effectiveRate;
        smoothing = 1.0 - std::exp(-100.0 / rate);
    }
    const auto newTrim = limit(settings.trim, 0.0f, 1.0f, 0.5f);
    if (trim != newTrim)
    {
        trim = newTrim;
        const auto dB = (trim - 0.5f) * (trim < 0.5f ? 36.0f : 48.0f);
        targetTrimGain = std::pow(10.0f, dB / 20.0f);
    }
    targetPan = limit(settings.pan, -1.0f, 1.0f, 0.0f);
    if (initialise)
    {
        trimGain = targetTrimGain;
        pan = targetPan;
    }
    for (std::size_t i = 0; i < bands.size(); ++i)
        bands[i].configure(settings.eqDb[i], eqFrequencies[i], rate, initialise);
}

Stereo ChannelProcessor::line(Stereo input, bool mono) noexcept
{
    trimGain = approach(trimGain, targetTrimGain, smoothing);
    for (auto& side : input)
        side = softClip(side * trimGain);
    return shape(input, mono);
}

Stereo ChannelProcessor::tape(Stereo input) noexcept
{
    return shape(input, false);
}

Stereo ChannelProcessor::shape(Stereo signal, bool mono) noexcept
{
    for (auto& side : signal)
        if (!std::isfinite(side))
            side = 0.0f;
    for (auto& band : bands)
        signal = band.process(signal, smoothing);

    pan = approach(pan, targetPan, smoothing);
    if (pan != 0.0f)
    {
        if (mono)
        {
            signal[0] *= std::sqrt(1.0f - pan);
            signal[1] *= std::sqrt(1.0f + pan);
        }
        else
        {
            signal[0] *= 1.0f - std::max(0.0f, pan);
            signal[1] *= 1.0f + std::min(0.0f, pan);
        }
    }
    return signal;
}
}
