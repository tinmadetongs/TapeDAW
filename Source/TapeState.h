#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <optional>

namespace tape
{
inline constexpr std::size_t trackCount = 8;
using TrackMask = std::uint32_t;
inline constexpr TrackMask allTracks = (TrackMask{1} << trackCount) - 1;
inline constexpr int projectRate = 48000;
inline constexpr double minimumTapeSpeed = 0.85;
inline constexpr double maximumTapeSpeed = 1.15;
inline constexpr int tapeMinutes = 60;
inline constexpr double tapeEnd = static_cast<double>(projectRate) * tapeMinutes * 60;
inline constexpr std::array<int, 7> eqFrequencies { 60, 150, 400, 1000, 2400, 6000, 15000 };

enum class SourceMode { line, tape, remix };
const char* modeLabel(SourceMode);
SourceMode nextMode(SourceMode);

struct Track
{
    static constexpr int audioChannels = 2;
    SourceMode mode = SourceMode::line;
    bool armed = false;
    bool muted = false;
    float trim = 0.5f;
    std::array<float, 2> sends {};
    float playbackLevel = 0.85f;
    float recordLevel = 0.85f;
    float pan = 0.0f;
    std::array<float, eqFrequencies.size()> eqDb {};
    float& activeLevel() { return armed ? recordLevel : playbackLevel; }
};

struct BounceRouting
{
    TrackMask sources = 0;
    TrackMask destination = 0;
};

struct RecordRouting
{
    TrackMask line = 0;
    BounceRouting bounce;
    const char* error = nullptr;

    TrackMask destinations() const noexcept { return line | bounce.destination; }
};

RecordRouting recordRouting(const std::array<Track, trackCount>&) noexcept;

enum class Motion { stopped, playing, recording, rewinding, forwarding, paused };
enum class Command { record, play, rewind, forward, stop, pause, returnToZero };

class StopGesture
{
public:
    Command press(Command, double monotonicSeconds);

private:
    std::optional<double> lastStop;
};

class Transport
{
public:
    bool command(Command, bool allowRecording = false);
    void setPositionFromAudio(double frames);
    void advance(double elapsedSeconds);
    void setVarispeed(float normalized);
    float getVarispeed() const { return varispeed; }
    double speedRatio() const;
    double positionFrames() const { return frames; }
    Motion motion() const { return state; }
    bool recordSelected() const { return state == Motion::recording
                                         || (state == Motion::paused && suspended == Motion::recording); }
    std::string counter() const;

private:
    Motion state = Motion::stopped;
    Motion suspended = Motion::stopped;
    double frames = 0.0;
    float varispeed = 0.5f;
};

struct TapeSettings
{
    float saturation = 0.0f;
    float wow = 0.0f;
    float flutter = 0.0f;
    float hiss = 0.0f;
    float rolloff = 0.0f;
    float wowRate = 0.5f;
    float flutterRate = 0.5f;
    float saturationTone = 0.5f;
    float hissTone = 0.5f;
};

enum class FxProcessor { off, hall, delay, chorus };
inline constexpr std::size_t fxProcessorCount = 3;

struct FxRouting
{
    std::array<FxProcessor, 2> sends { FxProcessor::hall, FxProcessor::delay };
    std::array<int, fxProcessorCount> returns { -1, -1, -1 };

    TrackMask returnMask() const noexcept;
    bool isReturn(std::size_t track) const noexcept { return (returnMask() & (TrackMask{1} << track)) != 0; }
};

struct FxRackSettings
{
    float hallTime = 0.7f, hallSize = 8.0f, hallQuality = 0.4f;
    float delayTime = 155.0f, delayQuality = 0.5f;
    float chorusWidth = 0.0f, chorusDepth = 0.5f, chorusDelay = 22.5f, chorusFeedback = 0.375f;
    bool hallBypassed = true, chorusBypassed = true, delayEnabled = false;
    FxRouting routing;
};

struct Session
{
    std::array<Track, trackCount> tracks {};
    Transport transport;
    TapeSettings tape;
    FxRackSettings fx;
    float masterLevel = 0.85f;
    bool masterMuted = false;
    std::array<std::array<float, 2>, trackCount + 1> meterPeaks {};
};
}
