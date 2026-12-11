#pragma once

#include "BbdDelay.h"
#include "Chorus.h"
#include "HallReverb.h"
#include <atomic>

namespace tape
{
using FxSends = std::array<Stereo, 2>;

// Shared by the idle monitor and tape stream on the audio thread.
class EffectsBus
{
public:
    void prepare(double rate) noexcept;
    void publish(const FxRackSettings&, const std::array<Track, trackCount>&) noexcept;
    void beginBlock() noexcept;
    bool isReturn(std::size_t track) const noexcept;
    TrackMask returnMask() const noexcept;
    Stereo output(std::size_t track) const noexcept;
    void send(std::size_t track, const Stereo& postFader, FxSends& sum) const noexcept;
    void advance(const FxSends&) noexcept;

private:
    HallReverb hall;
    BbdDelay delay;
    Chorus chorus;
    std::array<Stereo, fxProcessorCount> wet {};
    FxRouting routing;
    TrackMask returnTracks = 0;
    std::array<std::array<float, 2>, trackCount> sends {};
    std::array<std::array<std::atomic<float>, 2>, trackCount> targetSends {};
    // Four bits per one-based return, then two bits per send destination.
    std::atomic<unsigned> routes { 0 };
    std::atomic<float> hallTime { 0.7f }, size { 8.0f }, hallQuality { 0.4f };
    std::atomic<float> delayTime { 155.0f }, delayQuality { 0.5f };
    std::atomic<float> width { 0.0f }, depth { 0.5f }, chorusTime { 22.5f }, feedback { 0.375f };
    std::atomic<bool> chorusBypass { true };
    std::atomic<bool> bypass { true }, power { false };
};
}
