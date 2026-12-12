#pragma once

#include "TrackStorage.h"

namespace tape
{
// Runs on the playback grid. Each track reads the same fractional delay.
class TapePlayback
{
public:
    void configure(const TapeSettings&) noexcept;
    void process(TapeFrame&) noexcept;

private:
    static constexpr std::size_t historySize = 512;
    std::array<TapeFrame, historySize> history {};
    TapeFrame filtered {}, previousNoise {};
    std::size_t cursor = 0;
    double wowPhase = 0.0, flutterPhase = 0.0;
    std::uint32_t noiseState = 0x9e3779b9u;
    bool initialised = false;
    TapeSettings current, target;
};

// One instance per take, used only by its disk worker.
class TapeSaturation
{
public:
    explicit TapeSaturation(float amount, float tone = 0.5f) noexcept;
    void process(TapeFrame*, std::size_t count, TrackMask) noexcept;

private:
    float strength;
    float toneCoefficient;
    bool initialised = false;
    TapeFrame low {}, previousDrive {};
};
}
