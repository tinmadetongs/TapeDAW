#pragma once

#include "ChannelProcessor.h"
#include "TapeEmulation.h"
#include "EffectsBus.h"

#include <atomic>
#include <memory>
#include <thread>

namespace tape
{
enum class StreamStatus { running, endOfTape, readUnderrun, writeOverrun, storageError, deviceLost };

struct StreamLevels
{
    TrackMask playback = 0;
    TrackMask monitor = 0;
    TrackMask muted = 0;
    std::array<float, trackCount> playbackGain {};
    std::array<float, trackCount> recordGain {};
    float masterGain = 1.0f;
    std::array<ChannelSettings, trackCount> channels;
};

struct InputChannels
{
    const float* left = nullptr;
    const float* right = nullptr;
};

using TrackInputs = std::array<InputChannels, trackCount>;

using MeterPeaks = std::array<Stereo, trackCount + 1>;

// Used on the device thread when there is no running tape stream.
class LiveMonitor
{
public:
    LiveMonitor() noexcept;
    void setLevels(const StreamLevels&) noexcept;
    void process(const float*, const float*, float*, float*, int, double deviceRate) noexcept;
    void process(const TrackInputs&, float*, float*, int, double deviceRate, EffectsBus* effects = nullptr) noexcept;
    MeterPeaks meters() const noexcept;

private:
    StreamLevels current;
    std::atomic<TrackMask> mask { 0 };
    std::array<std::atomic<float>, trackCount> gains {};
    std::atomic<float> master { 1.0f };
    std::array<ChannelTargets, trackCount> channelTargets;
    std::array<ChannelProcessor, trackCount> lineChannels;
    std::array<std::array<std::atomic<float>, 2>, trackCount + 1> peaks {};
};

// Construction, updates, and finish run on the control thread.
// The audio caller must be detached before finish or destruction.
class TapeStream
{
public:
    TapeStream(TrackStorage&, double start, TrackMask recording, double deviceRate,
               BounceRouting bounce = {}, TapeSettings tape = {}, bool offline = false);
    ~TapeStream();
    TapeStream(const TapeStream&) = delete;
    TapeStream& operator=(const TapeStream&) = delete;

    void setLevels(const StreamLevels&) noexcept;
    void setSpeedRatio(double ratio) noexcept;
    void setTapePlayback(const TapeSettings&) noexcept;
    void setPaused(bool value) noexcept { paused.store(value); }
    void process(const float* left, const float* right, float* outputLeft, float* outputRight,
                 int sampleCount) noexcept;
    void process(const TrackInputs&, float*, float*, int, EffectsBus* effects = nullptr) noexcept;
    MeterPeaks meters() const noexcept;
    double positionFrames() const noexcept { return position.load(std::memory_order_relaxed); }
    StreamStatus status() const noexcept { return result.load(); }
    bool isRecording() const noexcept { return recordingMask != 0; }
    void interrupt() noexcept;
    void finish();

private:
    class FrameQueue;
    void fail(StreamStatus) noexcept;
    void work() noexcept;
    void readAhead();
    void drainCapture();
    bool playFrame(double offset, const StreamLevels&, Stereo&, MeterPeaks&, EffectsBus* effects = nullptr, FxSends* send = nullptr) noexcept;
    bool captureFrame(const TapeFrame& input, const StreamLevels&, MeterPeaks&) noexcept;
    void advancePhase(double requestedSpeed) noexcept;

    TrackStorage& storage;
    const FrameIndex origin;
    const TrackMask recordingMask;
    const BounceRouting bounce;
    const bool offlineRender;
    const double deviceRate;
    const double nominalStep;
    const double speedSmoothing;
    const float smoothing;
    std::unique_ptr<FrameQueue> playback;
    std::unique_ptr<FrameQueue> capture;
    std::array<TapeFrame, diskBlockFrames> diskBuffer {};
    FrameIndex readPosition;
    // Fractional tape coordinates relative to the read-ahead and take origin.
    double phase;
    double previousPhase = 0.0;
    double phaseCorrection = 0.0;
    double speed = 1.0;
    bool phaseStarted = false;
    bool hasPreviousInput = false;
    FrameIndex playbackBase = 0;
    FrameIndex nextUnprocessedFrame = 0;
    FrameIndex capturedFrames = 0;
    TapeFrame previousInput {};
    bool levelsInitialised = false;
    StreamLevels currentLevels;
    std::array<ChannelTargets, trackCount> channelTargets;
    std::array<ChannelProcessor, trackCount> lineChannels, tapeChannels;
    std::atomic<TrackMask> playbackMask { 0 };
    std::atomic<TrackMask> mutedMask { 0 };
    std::atomic<TrackMask> monitorMask { 0 };
    std::atomic<bool> paused { false };
    std::atomic<double> targetSpeed { 1.0 };
    std::array<std::atomic<float>, trackCount> playbackGain {};
    std::array<std::atomic<float>, trackCount> recordGain {};
    std::atomic<float> masterGain { 1.0f };
    std::array<std::array<std::atomic<float>, 2>, trackCount + 1> peakLevels {};
    std::atomic<double> position;
    std::atomic<StreamStatus> result { StreamStatus::running };
    std::atomic<bool> stopping { false };
    TapePlayback tapePlayback;
    TapeSaturation tapeSaturation;
    std::atomic<float> wow { 0.0f }, flutter { 0.0f }, hiss { 0.0f }, rolloff { 0.0f };
    std::atomic<float> wowRate { 0.5f }, flutterRate { 0.5f }, hissTone { 0.5f };
    std::thread worker;
};
}
