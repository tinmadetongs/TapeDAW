#pragma once

#include "TrackStorage.h"

namespace tape
{
class HallReverb
{
public:
    HallReverb();
    void prepare(double sampleRate) noexcept;
    void configure(float time, float size, float quality, bool bypass) noexcept;
    Stereo process(Stereo input) noexcept;

private:
    static constexpr std::size_t lines = 4;
    static constexpr std::size_t capacity = 131072;
    std::vector<std::array<float, lines>> delay;
    static constexpr std::size_t diffusionCapacity = 8192;
    std::array<std::array<Stereo, diffusionCapacity>, 2> diffusion {};
    std::array<std::array<std::size_t, 2>, 2> diffusionLength {};
    std::size_t diffusionCursor = 0;
    std::array<float, lines> filtered {}, held {}, reconstructed {};
    std::size_t cursor = 0;
    double rate = projectRate, clock = 0.0;
    float smoothing = 0.001f;
    float time = 0.7f, size = 8.0f, quality = 0.4f, blend = 0.0f;
    bool hasTail = false;
    std::size_t tailFrames = 0;
    float targetTime = 0.7f, targetSize = 8.0f, targetQuality = 0.4f, targetBlend = 0.0f;
};

}
