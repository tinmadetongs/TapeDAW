#pragma once

#include "TrackStorage.h"

#include <atomic>

namespace tape
{
struct ChannelSettings
{
    float trim = 0.5f;
    float pan = 0.0f;
    std::array<float, eqFrequencies.size()> eqDb {};
};

class ChannelTargets
{
public:
    void store(const ChannelSettings&) noexcept;
    ChannelSettings load() const noexcept;

private:
    std::atomic<float> trim { 0.5f };
    std::atomic<float> pan { 0.0f };
    std::array<std::atomic<float>, eqFrequencies.size()> eqDb {};
};

// Each instance owns one stereo signal path at its processing sample rate.
class ChannelProcessor
{
public:
    void configure(const ChannelSettings&, double sampleRate) noexcept;
    Stereo line(Stereo input, bool mono) noexcept;
    Stereo tape(Stereo input) noexcept;

private:
    struct Band
    {
        struct Coefficients
        {
            double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        };
        void configure(float dB, int frequency, double rate, bool initialise) noexcept;
        Stereo process(Stereo, double smoothing) noexcept;

        float gain = 0.0f;
        Coefficients current, target;
        std::array<double, 2> delay1 {}, delay2 {};
        bool active = false;
        bool transitioning = false;
    };

    Stereo shape(Stereo, bool mono) noexcept;
    std::array<Band, eqFrequencies.size()> bands;
    double rate = 0.0;
    double smoothing = 1.0;
    float trim = 0.5f;
    float trimGain = 1.0f, targetTrimGain = 1.0f;
    float pan = 0.0f, targetPan = 0.0f;
};
}
