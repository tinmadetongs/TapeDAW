#include "HallReverb.h"

#include <algorithm>
#include <cmath>

namespace tape
{
namespace
{
float bounded(float value, float min, float max, float fallback) noexcept
{
    return std::isfinite(value) ? std::clamp(value, min, max) : fallback;
}

float smooth(float value, float target, float coefficient) noexcept
{
    const auto delta = target - value;
    return std::abs(delta) < 0.00001f ? target : value + coefficient * delta;
}
}

HallReverb::HallReverb() : delay(capacity) { prepare(projectRate); }

void HallReverb::prepare(double sampleRate) noexcept
{
    rate = std::clamp(sampleRate, 8000.0, 768000.0);
    smoothing = static_cast<float>(1.0 - std::exp(-1.0 / (0.025 * rate)));
    cursor = 0;
    clock = 0.0;
    diffusion = {};
    diffusionCursor = 0;
    diffusionLength = {{
        { static_cast<std::size_t>(0.0047 * rate), static_cast<std::size_t>(0.0053 * rate) },
        { static_cast<std::size_t>(0.0079 * rate), static_cast<std::size_t>(0.0083 * rate) }
    }};
    blend = 0.0f;
    hasTail = false;
    tailFrames = 0;
    filtered = {};
    held = {};
    reconstructed = {};
    std::fill(delay.begin(), delay.end(), std::array<float, lines>{});
}

void HallReverb::configure(float newTime, float newSize, float newQuality, bool bypass) noexcept
{
    targetTime = bounded(newTime, 0.1f, 5.0f, 0.7f);
    targetSize = bounded(newSize, 0.1f, 10.0f, 8.0f);
    targetQuality = bounded(newQuality, 0.0f, 1.0f, 0.4f);
    targetBlend = bypass ? 0.0f : 1.0f;
}

Stereo HallReverb::process(Stereo input) noexcept
{
    blend = smooth(blend, targetBlend, smoothing);
    if (blend == 0.0f && targetBlend == 0.0f && !hasTail)
        return {};
    if (targetBlend != 0.0f)
        tailFrames = static_cast<std::size_t>(6.0 * rate);
    else if (tailFrames != 0)
        --tailFrames;
    hasTail = tailFrames != 0;

    time = smooth(time, targetTime, smoothing);
    size = smooth(size, targetSize, smoothing);
    quality = smooth(quality, targetQuality, smoothing);
    const float scale = 0.35f + 0.085f * size;
    const double internalRate = std::min(rate, quality < 0.5f
        ? 16000.0 + 2.0 * quality * (22050.0 - 16000.0)
        : 22050.0 + (2.0 * quality - 1.0) * std::max(0.0, rate - 22050.0));
    clock += internalRate / rate;
    const bool tick = clock >= 1.0;
    if (tick)
        clock -= 1.0;
    const auto fidelity = std::min(1.0f, (1.0f - quality) * 2.0f);
    const auto cutoff = std::min(static_cast<float>(0.45 * internalRate), 2750.0f + 13000.0f * quality);
    const auto lowpass = static_cast<float>(1.0 - std::exp(-6.283185307179586 * cutoff / rate));
    const auto steps = std::exp2(15.0f + 4.0f * quality);
    const auto soften = std::max(0.0f, 1.0f - 2.0f * quality);
    const auto reconstruction = static_cast<float>(1.0 - std::exp(-6.283185307179586 * 0.42 * internalRate / rate));
    constexpr std::array<float, lines> seconds { 0.0297f, 0.0371f, 0.0411f, 0.0533f };
    std::array<float, lines> taps {}, feedback {};
    for (std::size_t i = 0; i < lines; ++i)
    {
        const auto distance = seconds[i] * scale * static_cast<float>(rate);
        const auto whole = static_cast<std::size_t>(distance);
        const auto fraction = distance - static_cast<float>(whole);
        const auto near = (cursor + capacity - whole) % capacity;
        const auto far = (near + capacity - 1) % capacity;
        taps[i] = delay[near][i] + fraction * (delay[far][i] - delay[near][i]);
        auto& low = filtered[i];
        low += lowpass * (taps[i] - low);
        if (std::abs(low) < 1.0e-22f)
            low = 0.0f;
        if (tick)
        {
            // Preserve quieter tails with 16-bit spacing even at minimum.
            held[i] = std::trunc(low * steps) / steps;
        }
        auto& restored = reconstructed[i];
        restored += reconstruction * (held[i] - restored);
        if (std::abs(restored) < 1.0e-22f)
            restored = 0.0f;
        const auto vintage = held[i] + soften * (restored - held[i]);
        const auto coloured = taps[i] + fidelity * (vintage - taps[i]);
        const auto gain = std::exp(-6.9077553f * seconds[i] * scale / time);
        taps[i] = coloured;
        feedback[i] = coloured * gain;
    }
    const auto enableInput = targetBlend > 0.0f ? blend : 0.0f;
    for (auto& sample : input)
        sample = 0.25f * bounded(sample, -4.0f, 4.0f, 0.0f) * enableInput;
    for (std::size_t stage = 0; stage < diffusion.size(); ++stage)
        for (std::size_t side = 0; side < input.size(); ++side)
        {
            const auto tap = (diffusionCursor + diffusionCapacity - diffusionLength[stage][side])
                             % diffusionCapacity;
            const auto delayed = diffusion[stage][tap][side];
            const auto diffused = delayed - 0.58f * input[side];
            diffusion[stage][diffusionCursor][side] = input[side] + 0.58f * diffused;
            input[side] = diffused;
        }
    diffusionCursor = (diffusionCursor + 1) % diffusionCapacity;
    const auto l = input[0], r = input[1];
    const auto a = feedback[0] + feedback[1], b = feedback[0] - feedback[1];
    const auto c = feedback[2] + feedback[3], d = feedback[2] - feedback[3];
    delay[cursor] = { l + 0.5f * (a + c), r + 0.5f * (b + d),
                     -l + 0.5f * (a - c), -r + 0.5f * (b - d) };
    cursor = (cursor + 1) % capacity;
    return { 0.7f * blend * (taps[0] + taps[3]), 0.7f * blend * (taps[1] - taps[2]) };
}

}
