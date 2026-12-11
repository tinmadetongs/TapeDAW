#include "BbdDelay.h"

#include <algorithm>
#include <cmath>

namespace tape
{
namespace
{
float bound(float value, float low, float high, float fallback) noexcept
{
    return std::isfinite(value) ? std::clamp(value, low, high) : fallback;
}

float slewTo(float value, float target, float coefficient) noexcept
{
    const auto delta = target - value;
    return std::abs(delta) < 0.00001f ? target : value + coefficient * delta;
}
}

BbdDelay::BbdDelay() : memory(capacity) { prepare(48000.0); }

void BbdDelay::prepare(double sampleRate) noexcept
{
    rate = std::isfinite(sampleRate) ? std::clamp(sampleRate, 8000.0, 768000.0) : 48000.0;
    smoothing = static_cast<float>(1.0 - std::exp(-1.0 / (0.018 * rate)));
    slew = static_cast<float>(1.0 - std::exp(-1.0 / (0.055 * rate)));
    std::fill(memory.begin(), memory.end(), 0.0f);
    cursor = drain = 0;
    power = filtered = held = reconstructed = wetFilter = 0.0f;
    clock = 0.0;
    first = true;
}

void BbdDelay::configure(float milliseconds, float fidelity, bool powerOn) noexcept
{
    targetDelay = bound(milliseconds, 60.0f, 250.0f, 155.0f) * 0.001f;
    targetQuality = bound(fidelity, 0.0f, 1.0f, 0.5f);
    enabled = powerOn;
    if (first)
    {
        delay = targetDelay * static_cast<float>(rate);
        quality = targetQuality;
        power = enabled ? 1.0f : 0.0f;
        first = false;
    }
}

float BbdDelay::process(float input) noexcept
{
    power = slewTo(power, enabled ? 1.0f : 0.0f, smoothing);
    if (enabled)
        drain = static_cast<std::size_t>(3.0 * rate);
    else if (drain > 0)
        --drain;
    else if (power == 0.0f)
    {
        first = true;
        return 0.0f;
    }

    // One moving read head. Lengthening delays slows the read position
    // and lowering Time speeds it up. The slew bounds both directions.
    const auto delta = targetDelay * static_cast<float>(rate) - delay;
    delay += std::abs(delta) < 0.001f ? delta : std::clamp(delta * slew, -0.80f, 0.80f);
    quality = slewTo(quality, targetQuality, smoothing);
    const auto whole = static_cast<std::size_t>(delay);
    const auto fraction = delay - static_cast<float>(whole);
    const auto near = (cursor + capacity - whole) % capacity;
    const auto far = (near + capacity - 1) % capacity;
    const auto delayed = memory[near] + fraction * (memory[far] - memory[near]);

    const auto soften = std::max(0.0f, 1.0f - 2.0f * quality);
    const auto clockRange = rate - 5200.0;
    const auto midpoint = 5200.0 + 0.25 * clockRange;
    const auto floor = std::min(9000.0, midpoint);
    const auto internalRate = quality < 0.5f
        ? floor + 4.0 * quality * quality * (midpoint - floor)
        : 5200.0 + quality * quality * clockRange;
    const auto cutoff = std::min(0.40 * internalRate, 1500.0 + 14500.0 * quality * quality);
    const auto lowpass = static_cast<float>(1.0 - std::exp(-6.283185307179586 * cutoff / rate));
    wetFilter += lowpass * (delayed - wetFilter);
    if (std::abs(wetFilter) < 1.0e-22f)
        wetFilter = 0.0f;
    const auto excitation = (enabled ? bound(input, -4.0f, 4.0f, 0.0f) * power : 0.0f) + 0.28f * wetFilter;
    filtered += lowpass * (excitation - filtered);
    if (std::abs(filtered) < 1.0e-22f)
        filtered = 0.0f;
    clock += internalRate / rate;
    if (clock >= 1.0)
    {
        clock -= 1.0;
        // Bounded soft coloration without adding noise to an idle circuit.
        held = filtered / (1.0f + 0.14f * std::abs(filtered));
    }
    const auto reconstruction = static_cast<float>(1.0 - std::exp(-6.283185307179586 * 0.42 * internalRate / rate));
    reconstructed += reconstruction * (held - reconstructed);
    if (std::abs(reconstructed) < 1.0e-22f)
        reconstructed = 0.0f;
    memory[cursor] = held + soften * (reconstructed - held);
    cursor = (cursor + 1) % capacity;
    return wetFilter * power;
}
}
