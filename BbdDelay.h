#pragma once

#include <vector>
#include <cstddef>

namespace tape
{
class BbdDelay
{
public:
    BbdDelay();
    void prepare(double sampleRate) noexcept;
    void configure(float milliseconds, float quality, bool enabled) noexcept;
    float process(float input) noexcept;

private:
    static constexpr std::size_t capacity = 262144;
    std::vector<float> memory;
    std::size_t cursor = 0, drain = 0;
    double rate = 48000.0, clock = 0.0;
    float delay = 0.0f, targetDelay = 0.155f, quality = 0.5f, targetQuality = 0.5f;
    float power = 0.0f, smoothing = 0.0f, slew = 0.0f;
    float filtered = 0.0f, held = 0.0f, reconstructed = 0.0f, wetFilter = 0.0f;
    bool enabled = false, first = true;
};
}
