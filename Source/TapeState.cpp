#include "TapeState.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace tape
{
TrackMask FxRouting::returnMask() const noexcept
{
    TrackMask result = 0;
    for (const auto track : returns)
        if (track >= 0 && track < static_cast<int>(trackCount))
            result |= TrackMask{1} << track;
    return result;
}

const char* modeLabel(SourceMode mode)
{
    switch (mode)
    {
        case SourceMode::line: return "LINE";
        case SourceMode::tape: return "TAP";
        case SourceMode::remix: return "RMX";
    }
    return "LINE";
}

SourceMode nextMode(SourceMode mode)
{
    switch (mode)
    {
        case SourceMode::line: return SourceMode::tape;
        case SourceMode::tape: return SourceMode::remix;
        case SourceMode::remix: return SourceMode::line;
    }
    return SourceMode::line;
}

RecordRouting recordRouting(const std::array<Track, trackCount>& tracks) noexcept
{
    RecordRouting routing;
    for (std::size_t i = 0; i < tracks.size(); ++i)
    {
        const auto& track = tracks[i];
        const auto bit = TrackMask{1} << i;
        switch (track.mode)
        {
            case SourceMode::line:
                if (track.armed)
                    routing.line |= bit;
                break;
            case SourceMode::tape:
                if (track.armed)
                {
                    if (routing.bounce.destination != 0)
                    {
                        routing.error = "Arm only one TAP track as the bounce destination.";
                        return routing;
                    }
                    routing.bounce.destination = bit;
                }
                break;
            case SourceMode::remix:
                if (track.armed)
                {
                    routing.error = "Disarm RMX tracks before recording. Use an armed TAP track for the bounce.";
                    return routing;
                }
                routing.bounce.sources |= bit;
                break;
        }
    }
    if (routing.destinations() == 0)
        routing.error = "Arm a LINE track to record, or a TAP track to bounce.";
    else if (routing.bounce.destination != 0 && routing.bounce.sources == 0)
        routing.error = "Set at least one source track to RMX before bouncing.";
    if (routing.bounce.destination == 0)
        routing.bounce.sources = 0;
    return routing;
}

Command StopGesture::press(Command action, double monotonicSeconds)
{
    constexpr double doubleStopSeconds = 0.6;
    if (action != Command::stop || !std::isfinite(monotonicSeconds))
    {
        lastStop.reset();
        return action;
    }
    if (lastStop && monotonicSeconds >= *lastStop && monotonicSeconds - *lastStop <= doubleStopSeconds)
    {
        lastStop.reset();
        return Command::returnToZero;
    }
    lastStop = monotonicSeconds;
    return Command::stop;
}

bool Transport::command(Command action, bool allowRecording)
{
    if (action == Command::record && (!allowRecording || frames >= tapeEnd))
        return false;

    if (action == Command::pause)
    {
        if (state == Motion::paused)
        {
            state = suspended;
            suspended = Motion::stopped;
        }
        else
        {
            suspended = state;
            state = Motion::paused;
        }
        return true;
    }

    if (action == Command::record && state == Motion::paused)
    {
        suspended = Motion::recording;
        return true;
    }

    suspended = Motion::stopped;
    switch (action)
    {
        case Command::play: state = frames < tapeEnd ? Motion::playing : Motion::stopped; break;
        case Command::forward: state = frames < tapeEnd ? Motion::forwarding : Motion::stopped; break;
        case Command::rewind: state = frames > 0.0 ? Motion::rewinding : Motion::stopped; break;
        case Command::returnToZero: frames = 0.0; state = Motion::stopped; break;
        case Command::stop: state = Motion::stopped; break;
        case Command::record: state = Motion::recording; break;
        case Command::pause: break;
    }
    return true;
}

void Transport::advance(double elapsedSeconds)
{
    if (!std::isfinite(elapsedSeconds) || elapsedSeconds <= 0.0)
        return;

    double speed = 0.0;
    switch (state)
    {
        case Motion::playing: speed = speedRatio(); break;
        case Motion::rewinding: speed = -12.0; break;
        case Motion::forwarding: speed = 12.0; break;
        case Motion::paused:
        case Motion::recording:
        case Motion::stopped: return;
    }

    frames = std::clamp(frames + (elapsedSeconds * speed) * projectRate, 0.0, tapeEnd);
    if ((speed < 0.0 && frames == 0.0) || (speed > 0.0 && frames == tapeEnd))
        command(Command::stop);
}

void Transport::setPositionFromAudio(double audioFrames)
{
    if (std::isfinite(audioFrames))
        frames = std::clamp(audioFrames, 0.0, tapeEnd);
}

void Transport::setVarispeed(float normalized)
{
    if (std::isfinite(normalized))
        varispeed = std::clamp(normalized, 0.0f, 1.0f);
}

double Transport::speedRatio() const
{
    return 1.0 + (static_cast<double>(varispeed) - 0.5) * 0.30;
}

std::string Transport::counter() const
{
    const auto seconds = static_cast<int>(frames / projectRate);
    char buffer[16] {};
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", seconds / 3600,
                  (seconds / 60) % 60, seconds % 60);
    return buffer;
}
}
