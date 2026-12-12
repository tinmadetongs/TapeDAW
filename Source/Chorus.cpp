#include "Chorus.h"

#include <algorithm>
#include <cmath>

namespace tape
{
namespace
{
constexpr double twoPi = 6.283185307179586;
constexpr float returnGain = 1.8f;

float bounded(float value, float low, float high, float fallback) noexcept
{
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

float smooth(float value, float target, float coefficient) noexcept
{
    const auto delta = target - value;
    return std::abs(delta) < 0.00001f ? target : value + delta * coefficient;
}
}

Chorus::Chorus() : memory(capacity) { prepare(projectRate); }

void Chorus::prepare(double sampleRate) noexcept
{
    rate = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000.0, 768000.0) : projectRate;
    smoothing = static_cast<float>(1.0 - std::exp(-1.0 / (0.024 * rate)));
    std::fill(memory.begin(), memory.end(), Stereo{});
    cursor = drain = 0;
    phase = 0.0;
    wet = 0.0f;
    first = true;
}

void Chorus::configure(float newWidth, float newDepth, float milliseconds, float newFeedback, bool off) noexcept
{
    targetWidth = bounded(newWidth, 0.0f, 1.0f, 0.0f);
    targetDepth = bounded(newDepth, 0.0f, 1.0f, 0.5f);
    targetDelayMs = bounded(milliseconds, 5.0f, 40.0f, 22.5f);
    targetFeedback = bounded(newFeedback, 0.0f, 0.75f, 0.375f);
    bypass = off;
    if (first)
    {
        width = targetWidth;
        depth = targetDepth;
        delayMs = targetDelayMs;
        feedback = targetFeedback;
        wet = bypass ? 0.0f : 1.0f;
        first = false;
    }
}

float Chorus::tap(std::size_t side, float samples) const noexcept
{
    const auto whole = static_cast<std::size_t>(samples);
    const auto fraction = samples - static_cast<float>(whole);
    const auto near = (cursor + capacity - whole) % capacity;
    const auto far = (near + capacity - 1) % capacity;
    return memory[near][side] + fraction * (memory[far][side] - memory[near][side]);
}

Stereo Chorus::process(Stereo input) noexcept
{
    wet = smooth(wet, bypass ? 0.0f : 1.0f, smoothing);
    if (!bypass)
        drain = static_cast<std::size_t>(2.0 * rate);
    else if (drain > 0)
        --drain;
    else if (wet == 0.0f)
        return {};

    width = smooth(width, targetWidth, smoothing);
    depth = smooth(depth, targetDepth, smoothing);
    delayMs = smooth(delayMs, targetDelayMs, smoothing);
    feedback = smooth(feedback, targetFeedback, smoothing);
    const auto samplesPerMs = static_cast<float>(rate * 0.001);
    const auto base = delayMs * samplesPerMs;
    const auto excursion = depth * std::min(7.0f, delayMs * 0.45f) * samplesPerMs;
    const auto left = bounded(input[0], -4.0f, 4.0f, 0.0f);
    const auto right = bounded(input[1], -4.0f, 4.0f, 0.0f);
    const auto mid = 0.5f * (left + right);
    const auto side = 0.5f * (left - right) * width;
    Stereo result {};
    for (std::size_t channel = 0; channel < result.size(); ++channel)
    {
        const auto offset = phase + static_cast<double>(channel) * width * twoPi * 0.5;
        const auto voice1 = base + excursion * static_cast<float>(std::sin(offset));
        const auto voice2 = base * 1.12f + excursion * static_cast<float>(std::sin(offset + twoPi * 0.31));
        // Closely spaced voices reinforce the comb at short delays. The
        // positive weights sum to one, so feedback stays below unity.
        result[channel] = 0.67f * tap(channel, voice1) + 0.33f * tap(channel, voice2);
        const auto source = bypass ? 0.0f : (mid + (channel == 0 ? side : -side)) * 0.45f * wet;
        const auto write = source + feedback * result[channel];
        memory[cursor][channel] = std::abs(write) < 1.0e-22f ? 0.0f : write;
    }
    cursor = (cursor + 1) % capacity;
    phase += twoPi * 0.42 / rate;
    if (phase >= twoPi)
        phase -= twoPi;
    const auto outputMid = (result[0] + result[1]) * 0.5f;
    const auto outputSide = (result[0] - result[1]) * 0.5f * width;
    // Calibrate the wet return after the feedback loop so the extra level
    // does not increase regeneration at high Feedback settings.
    const auto outputGain = wet * returnGain;
    return { outputGain * (outputMid + outputSide), outputGain * (outputMid - outputSide) };
}
}
