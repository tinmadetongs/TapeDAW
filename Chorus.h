#pragma once

#include "TrackStorage.h"

namespace tape
{
class Chorus
{
public:
    Chorus();
    void prepare(double sampleRate) noexcept;
    void configure(float width, float depth, float milliseconds, float feedback, bool bypass) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    static constexpr std::size_t capacity = 65536;
    float tap(std::size_t side, float samples) const noexcept;

    std::vector<Stereo> memory;
    std::size_t cursor = 0, drain = 0;
    double rate = projectRate, phase = 0.0;
    float smoothing = 0.0f;
    bool first = true, bypass = true;
    float width = 0.0f, depth = 0.5f, delayMs = 22.5f, feedback = 0.375f, wet = 0.0f;
    float targetWidth = 0.0f, targetDepth = 0.5f, targetDelayMs = 22.5f, targetFeedback = 0.375f;
};
}
