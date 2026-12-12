#include "TapeState.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <string_view>

namespace
{
using namespace tape;
int failures = 0;

void check(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << message << '\n';
        ++failures;
    }
}

void mixer()
{
    Session session;
    check(session.tracks.size() == 8 && Track::audioChannels == 2, "Expected eight stereo tracks");
    check(session.meterPeaks.size() == 9 && session.meterPeaks[8].size() == 2,
          "Expected nine stereo meters");
    auto& track = session.tracks[0];
    check(track.mode == SourceMode::line && !track.armed, "Incorrect default channel state");
    for (const auto* label : { "TAP", "RMX", "LINE" })
    {
        track.mode = nextMode(track.mode);
        check(std::string_view(modeLabel(track.mode)) == label, "Incorrect mode cycle or label");
    }
    track.activeLevel() = 0.3f;
    track.armed = true;
    track.activeLevel() = 0.6f;
    check(track.recordLevel == 0.6f && track.playbackLevel == 0.3f, "Arming overwrote playback level");
    track.armed = false;
    check(track.activeLevel() == 0.3f, "Disarming did not restore playback level");
    check(!session.tracks[1].armed && session.tracks[1].playbackLevel == 0.85f,
          "Channel edits leaked to another track");
}

void bounceRouting()
{
    Session session;
    auto& tracks = session.tracks;
    tracks[0].mode = SourceMode::remix;
    tracks[4].mode = SourceMode::tape;
    tracks[4].armed = true;
    tracks[7].armed = true;
    const auto routing = recordRouting(tracks);
    check(routing.error == nullptr && routing.line == 128 && routing.bounce.sources == 1
              && routing.bounce.destination == 16 && routing.destinations() == (16 | 128),
          "Bounce and LINE recording routes did not resolve independently");
    tracks[5].mode = SourceMode::tape;
    tracks[5].armed = true;
    check(recordRouting(tracks).error != nullptr, "Multiple bounce destinations were accepted");
    tracks[5].armed = false;
    tracks[0].armed = true;
    check(recordRouting(tracks).error != nullptr, "An armed RMX source was accepted");
    tracks[0].armed = false;
    tracks[0].mode = SourceMode::tape;
    check(recordRouting(tracks).error != nullptr, "A bounce without an RMX source was accepted");
    tracks[4].armed = false;
    tracks[0].mode = SourceMode::remix;
    const auto line = recordRouting(tracks);
    check(line.error == nullptr && line.destinations() == 128 && line.bounce.sources == 0,
          "RMX playback interfered with ordinary LINE recording");
}

void transport()
{
    Transport t;
    t.command(Command::pause);
    check(t.motion() == Motion::paused, "Pause should latch while stopped");
    check(t.command(Command::record, true) && t.motion() == Motion::paused && t.recordSelected(),
          "REC should enter standby with PAUSE latched");
    t.advance(1.0);
    check(t.positionFrames() == 0.0, "Tape moved during record standby");
    t.command(Command::stop);
    check(!t.recordSelected(), "STOP should clear record standby");
    t.command(Command::play);
    t.advance(3.0);
    t.command(Command::pause);
    t.advance(10.0);
    check(t.motion() == Motion::paused && t.positionFrames() == 3.0 * projectRate,
          "Pause changed position");
    check(!t.command(Command::record) && t.motion() == Motion::paused, "REC changed state");
    t.command(Command::pause);
    t.advance(1.0);
    check(t.motion() == Motion::playing && t.positionFrames() == 4.0 * projectRate,
          "Pause toggle did not resume play");
    t.command(Command::stop);
    t.advance(1.0);
    check(t.motion() == Motion::stopped && t.positionFrames() == 4.0 * projectRate,
          "Stop must hold the playhead");
    t.command(Command::forward);
    t.command(Command::pause);
    t.command(Command::play);
    t.advance(1.0);
    check(t.motion() == Motion::playing && t.positionFrames() == 5.0 * projectRate,
          "Play should replace a paused wind command");
    check(t.command(Command::record, true) && t.motion() == Motion::recording,
          "A validated record command should enter recording");
    t.advance(1.0);
    check(t.positionFrames() == 5.0 * projectRate, "GUI time moved the recording clock");
    t.setPositionFromAudio(5.0 * projectRate + 128.0);
    check(t.command(Command::pause) && t.motion() == Motion::paused && t.recordSelected(),
          "Pause should hold a recording with REC still selected");
    t.command(Command::pause);
    check(t.motion() == Motion::recording, "Second PAUSE should resume recording");
    t.command(Command::stop);
    check(t.positionFrames() == 5.0 * projectRate + 128.0,
          "Stopping recording did not retain the audio-driven position");
}

void doubleStop()
{
    Transport t;
    StopGesture gesture;
    const auto press = [&](Command action, double time) { t.command(gesture.press(action, time)); };
    press(Command::forward, 1.0);
    t.advance(2.0);
    press(Command::stop, 3.0);
    check(t.motion() == Motion::stopped && t.counter() == "00:00:24", "First STOP must hold position");
    press(Command::stop, 4.0);
    check(t.counter() == "00:00:24", "A distant STOP must not reset the counter");
    press(Command::pause, 4.1);
    press(Command::stop, 4.2);
    check(t.counter() == "00:00:24", "An intervening transport command must break the gesture");
    press(Command::stop, 4.4);
    check(t.motion() == Motion::stopped && t.positionFrames() == 0.0 && t.counter() == "00:00:00",
          "Double STOP must reset to zero without advancing the clock");
}

void boundaries()
{
    Transport t;
    t.command(Command::rewind);
    check(t.motion() == Motion::stopped, "Rewind at the beginning should remain stopped");
    t.command(Command::forward);
    t.advance(1.0);
    check(t.positionFrames() == 12.0 * projectRate, "Incorrect fast-forward rate");
    t.command(Command::rewind);
    t.advance(0.5);
    check(t.positionFrames() == 6.0 * projectRate, "Incorrect rewind rate");
    t.advance(3.0);
    check(t.motion() == Motion::stopped && t.positionFrames() == 0.0, "Rewind underflow");
    t.command(Command::forward);
    t.advance(3600.0);
    check(t.motion() == Motion::stopped && t.positionFrames() == tapeEnd, "End of tape overflow");
    t.command(Command::play);
    check(t.motion() == Motion::stopped, "Play at end of tape should remain stopped");
}

void counter()
{
    Transport t;
    check(t.counter() == "00:00:00" && t.speedRatio() == 1.0, "Incorrect initial transport display");
    t.command(Command::play);
    t.setVarispeed(2.0f);
    check(std::abs(t.speedRatio() - 1.15) < 1e-12, "Incorrect upper varispeed limit");
    t.advance(60.0);
    check(t.counter() == "00:01:09", "Counter did not follow fast playback");
    t.setVarispeed(-1.0f);
    check(std::abs(t.speedRatio() - 0.85) < 1e-12, "Incorrect lower varispeed limit");
    t.advance(60.0);
    check(t.counter() == "00:02:00", "Counter did not follow slow playback");
    t.setVarispeed(std::numeric_limits<float>::quiet_NaN());
    t.advance(std::numeric_limits<double>::infinity());
    t.advance(-1.0);
    check(t.counter() == "00:02:00" && t.getVarispeed() == 0.0f, "Invalid input changed transport");
}
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::cerr << "Expected one test suite name.\n";
        return 2;
    }
    const std::string_view suite(argv[1]);
    if (suite == "mixer") mixer();
    else if (suite == "bounce-routing") bounceRouting();
    else if (suite == "transport") transport();
    else if (suite == "boundaries") boundaries();
    else if (suite == "double-stop") doubleStop();
    else if (suite == "counter") counter();
    else
    {
        std::cerr << "Unknown test suite: " << suite << '\n';
        return 2;
    }
    return failures == 0 ? 0 : 1;
}
