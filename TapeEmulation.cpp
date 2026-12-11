#include "TapeEmulation.h"

#include <algorithm>
#include <cmath>

namespace tape
{
namespace
{
constexpr float pi = 3.14159265358979323846f;
constexpr unsigned wowPeriod = 80000;     // 0.60 Hz at 48 kHz
constexpr unsigned flutterPeriod = 5647; // approximately 8.50 Hz
constexpr float smoothing = 0.00104f;    // approximately 20 ms at 48 kHz

float amount(float value) noexcept
{
    return std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
}

float smooth(float value, float target) noexcept
{
    const auto delta = target - value;
    return std::abs(delta) < 1.0e-6f ? target : value + delta * smoothing;
}

float excursion(double phase) noexcept
{
    return 1.0f - std::cos(2.0f * pi * static_cast<float>(phase));
}

float whiteNoise(std::uint32_t& state) noexcept
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return static_cast<float>(state >> 8) * (2.0f / 16777216.0f) - 1.0f;
}
}

void TapePlayback::configure(const TapeSettings& settings) noexcept
{
    target.wow = amount(settings.wow);
    target.flutter = amount(settings.flutter);
    target.hiss = amount(settings.hiss);
    target.rolloff = amount(settings.rolloff);
    target.wowRate = amount(settings.wowRate);
    target.flutterRate = amount(settings.flutterRate);
    target.hissTone = amount(settings.hissTone);
    if (!initialised)
    {
        current = target;
        initialised = true;
    }
}

void TapePlayback::process(TapeFrame& frame) noexcept
{
    current.wow = smooth(current.wow, target.wow);
    current.flutter = smooth(current.flutter, target.flutter);
    current.hiss = smooth(current.hiss, target.hiss);
    current.rolloff = smooth(current.rolloff, target.rolloff);
    current.wowRate = smooth(current.wowRate, target.wowRate);
    current.flutterRate = smooth(current.flutterRate, target.flutterRate);
    current.hissTone = smooth(current.hissTone, target.hissTone);

    // Causal, bounded modulation around a nominal delay. It never changes
    // the transport counter, capture coordinates or relative track timing.
    const float delay = (current.wow > 0.0f ? 192.0f * current.wow * excursion(wowPhase) : 0.0f)
                      + (current.flutter > 0.0f ? 9.0f * current.flutter * excursion(flutterPhase) : 0.0f);
    wowPhase += (0.5 + current.wowRate) / wowPeriod;
    flutterPhase += (0.5 + current.flutterRate) / flutterPeriod;
    if (wowPhase >= 1.0)
        wowPhase -= 1.0;
    if (flutterPhase >= 1.0)
        flutterPhase -= 1.0;

    history[cursor] = frame;
    const auto whole = static_cast<std::size_t>(delay);
    const auto fraction = delay - static_cast<float>(whole);
    const auto recent = (cursor + historySize - whole) % historySize;
    const auto older = (recent + historySize - 1) % historySize;
    cursor = (cursor + 1) % historySize;
    const auto cutoff = 1.0f - 0.70f * current.rolloff;
    const auto noiseTilt = 0.72f + 1.2f * (current.hissTone - 0.5f);
    const auto noiseGain = 0.005f * current.hiss * current.hiss * (1.72f / std::max(1.72f, 1.0f + noiseTilt));
    if (delay == 0.0f && cutoff == 1.0f && noiseGain == 0.0f)
    {
        filtered = frame;
        return;
    }

    for (std::size_t track = 0; track < trackCount; ++track)
        for (std::size_t side = 0; side < 2; ++side)
        {
            const auto a = history[recent][track][side];
            const auto b = history[older][track][side];
            const auto sample = a + (b - a) * fraction;
            auto& low = filtered[track][side];
            low = cutoff == 1.0f ? sample : low + cutoff * (sample - low);
            if (std::abs(low) < 1.0e-25f)
                low = 0.0f;
            auto output = low;
            if (noiseGain > 0.0f)
            {
                auto& last = previousNoise[track][side];
                const auto noise = whiteNoise(noiseState);
                output += noiseGain * (noise - noiseTilt * last);
                last = noise;
            }
            frame[track][side] = output;
        }
}

TapeSaturation::TapeSaturation(float value, float tone) noexcept
    : strength(amount(value)), toneCoefficient(0.32f + 0.48f * (amount(tone) - 0.5f)) {}

void TapeSaturation::process(TapeFrame* frames, std::size_t count, TrackMask tracks) noexcept
{
    if (strength == 0.0f)
        return;

    const auto drive = 1.0f + 2.0f * strength;
    for (std::size_t i = 0; i < count; ++i)
    {
        for (std::size_t track = 0; track < trackCount; ++track)
        {
            if ((tracks & (TrackMask{1} << track)) == 0)
                continue;
            for (std::size_t side = 0; side < 2; ++side)
            {
                auto& sample = frames[i][track][side];
                auto& lowpass = low[track][side];
                lowpass = initialised ? lowpass + toneCoefficient * (sample - lowpass) : sample;
                const auto driven = (0.82f * sample + 0.18f * lowpass) * drive;
                auto& previous = previousDrive[track][side];
                if (!initialised)
                    previous = driven;
                // First-order antiderivative anti-aliasing, applied only to
                // the nonlinear residual to keep the small-signal path flat.
                const auto average = (driven + previous) * 0.5f;
                const auto shaped = (driven + previous)
                    / (std::sqrt(1.0f + driven * driven) + std::sqrt(1.0f + previous * previous));
                previous = driven;
                sample = std::clamp(sample + strength * (shaped - average) / drive,
                                    -maximumStoredSample, maximumStoredSample);
            }
        }
        initialised = true;
    }
}
}
