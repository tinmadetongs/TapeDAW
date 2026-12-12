#include "TapeStream.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace
{
using namespace tape;
namespace fs = std::filesystem;

void check(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

bool close(float actual, float expected)
{
    return std::abs(actual - expected) < 0.00001f;
}

class TemporaryCassette
{
public:
    TemporaryCassette()
    {
        const auto tick = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int i = 0; i < 100; ++i)
        {
            auto candidate = fs::temp_directory_path() /
                             ("TapeDAW-test-" + std::to_string(tick) + "-" + std::to_string(i));
            if (fs::create_directory(candidate))
            {
                path = std::move(candidate);
                return;
            }
        }
        throw std::runtime_error("Could not reserve a temporary cassette.");
    }

    ~TemporaryCassette()
    {
        std::error_code error;
        fs::remove_all(path, error);
    }

    fs::path path;
};

void writeConstant(TrackStorage& storage, FrameIndex at, std::size_t count, TrackMask mask, Stereo value)
{
    std::array<TapeFrame, diskBlockFrames> data {};
    for (auto& frame : data)
        frame.fill(value);
    storage.beginTake(at, mask);
    while (count > 0)
    {
        const auto block = std::min(count, data.size());
        storage.append(data.data(), block);
        count -= block;
    }
    storage.finishTake(true);
}

void overwrite(const fs::path& folder)
{
    constexpr auto track8 = TrackMask{1} << 7;
    constexpr FrameIndex start = 100000002;
    {
        TrackStorage storage(folder);
        writeConstant(storage, start, 3 * diskBlockFrames, 1 | track8, { 0.25f, -0.125f });
        writeConstant(storage, start + 10, 12, 1, { -0.5f, 0.75f });
        writeConstant(storage, start + 15, 2, 1, { 0.125f, 0.5f });
        writeConstant(storage, start + 3 * diskBlockFrames + 6, 2, 1, { 0.25f, 0.25f });
        writeConstant(storage, start + 3 * diskBlockFrames - 5, 2, 1, { 0.5f, 0.5f });
    }

    TrackStorage reopened(folder);
    std::array<TapeFrame, 26> read {};
    reopened.read(start - 2, read.data(), read.size());
    for (std::size_t i = 0; i < read.size(); ++i)
    {
        const auto position = static_cast<int>(i) - 2;
        Stereo expected {};
        if (position >= 0)
            expected = { 0.25f, -0.125f };
        if (position >= 10 && position < 22)
            expected = { -0.5f, 0.75f };
        if (position >= 15 && position < 17)
            expected = { 0.125f, 0.5f };

        check(read[i][0] == expected, "Punch-in did not retain the correct audio on both sides");
        check(read[i][7] == (position < 0 ? Stereo{} : Stereo{ 0.25f, -0.125f }), "Unarmed track was changed");
        check(read[i][1] == Stereo{}, "Empty track was not silent");
    }

    reopened.read(start + 3 * diskBlockFrames - 5, read.data(), read.size());
    check(read[0][0] == Stereo{ 0.5f, 0.5f } && read[2][0] == Stereo{ 0.25f, -0.125f },
          "Out-of-order punch-ins damaged indexed audio");
    check(read[5][0] == Stereo{} && read[10][0] == Stereo{} && read[11][0] == Stereo{ 0.25f, 0.25f },
          "Gaps after earlier audio were not silent");
}

void failedPublish(const fs::path& folder)
{
    {
        TrackStorage storage(folder);
        writeConstant(storage, 2, 3, 1, { 0.25f, 0.5f });
        storage.beginTake(2, 1);
        TapeFrame replacement {};
        replacement[0] = { 1.0f, 1.0f };
        storage.append(&replacement, 1);
        fs::create_directory(folder / "take-2");
        std::ofstream(folder / "take-2" / "occupied") << "simulated rename collision";
        bool failed = false;
        try { storage.finishTake(true); }
        catch (const fs::filesystem_error&) { failed = true; }
        check(failed && storage.hasInterruptedTake(), "A failed publish was not reported and retained");
        TapeFrame read {};
        storage.read(2, &read, 1);
        check(read[0] == Stereo{ 0.25f, 0.5f }, "Failed publish changed audible audio");
        fs::remove_all(folder / "take-2");
    }
    TrackStorage reopened(folder);
    check(reopened.hasInterruptedTake(), "Interrupted take was not found on restart");
    TapeFrame read {};
    reopened.read(2, &read, 1);
    check(read[0] == Stereo{ 0.25f, 0.5f }, "Pending take was applied on reopen");
    writeConstant(reopened, 3, 1, 1, { 0.0f, 0.0f });
    reopened.read(3, &read, 1);
    check(read[0] == Stereo{} && fs::exists(folder / "interrupted-1" / "track-1.f32"),
          "Silent replacement or archival of interrupted material failed");
}

void duplex(const fs::path& folder)
{
    TrackStorage storage(folder);
    writeConstant(storage, 20, 10, 1, { 0.75f, 0.75f });
    writeConstant(storage, 20, 10, 2, { 0.5f, -0.25f });
    {
        TapeStream stream(storage, 22, 1 | 4, projectRate);
        StreamLevels levels;
        levels.playback = 1 | 2;
        levels.playbackGain.fill(1.0f);
        levels.recordGain[0] = 0.5f;
        levels.recordGain[2] = 1.0f;
        levels.masterGain = 0.5f;
        stream.setLevels(levels);
        constexpr std::array<float, 5> l { 0.25f, 0.5f, 0.75f, 0.125f, -0.25f };
        constexpr std::array<float, 5> r { -0.125f, -0.25f, -0.375f, 0.25f, 0.5f };
        std::array<float, 5> outL {};
        std::array<float, 5> outR {};
        stream.process(l.data(), r.data(), outL.data(), outR.data(), 2);
        stream.process(l.data() + 2, r.data() + 2, outL.data() + 2, outR.data() + 2, 3);
        for (std::size_t i = 0; i < outL.size(); ++i)
            check(outL[i] == 0.25f && outR[i] == -0.125f, "Unarmed playback or destination exclusion failed");
        const auto meters = stream.meters();
        check(meters[0] == Stereo{ 0.375f, 0.25f } && meters[trackCount] == Stereo{ 0.25f, 0.125f },
              "REC or master meters did not follow the signal");
        stream.finish();
        check(stream.status() == StreamStatus::running && stream.positionFrames() == 27,
              "A normal STOP did not drain the queued tail or preserve the stop position");
    }
    std::array<TapeFrame, 7> read {};
    storage.read(21, read.data(), read.size());
    check(read.front()[0] == Stereo{ 0.75f, 0.75f } && read.back()[0] == Stereo{ 0.75f, 0.75f },
          "Punch-in damaged an adjacent frame");
    check(read[1][0] == Stereo{ 0.125f, -0.0625f } && read[5][2] == Stereo{ -0.25f, 0.5f },
          "Stereo capture, the armed gain or the second armed track was incorrect");

    TapeStream interrupted(storage, 22, 1, projectRate);
    StreamLevels levels;
    levels.recordGain[0] = 1.0f;
    interrupted.setLevels(levels);
    const float replacement = -1.0f;
    interrupted.process(&replacement, nullptr, nullptr, nullptr, 1);
    interrupted.interrupt();
    interrupted.finish();
    storage.read(22, read.data(), 1);
    check(read[0][0] == Stereo{ 0.125f, -0.0625f } && interrupted.positionFrames() == 22,
          "Device loss altered committed audio or failed to restore the punch-in position");
}

StreamLevels unity()
{
    StreamLevels levels;
    levels.playback = 1;
    levels.playbackGain[0] = levels.recordGain[0] = 1.0f;
    return levels;
}

void sampleRates(const fs::path& folder)
{
    TrackStorage storage(folder);
    for (const double rate : { 44100.0, 96000.0 })
    {
        const FrameIndex origin = rate == 44100.0 ? 100 : 200;
        std::array<float, 20> input {};
        const auto step = projectRate / rate;
        for (std::size_t i = 0; i < input.size(); ++i)
            input[i] = static_cast<float>(static_cast<double>(i) * step * 0.01);
        const auto tapeLength = static_cast<int>(static_cast<double>(input.size() - 1) * step) + 1;
        {
            TapeStream recorder(storage, origin, 1, rate);
            recorder.setLevels(unity());
            recorder.process(input.data(), nullptr, nullptr, nullptr, 7);
            recorder.process(input.data() + 7, nullptr, nullptr, nullptr, 13);
            recorder.finish();
            check(recorder.positionFrames() == static_cast<double>(origin + tapeLength),
                  "Recorder drifted from the number of committed project frames");
        }

        std::array<TapeFrame, 32> audio {};
        storage.read(origin, audio.data(), audio.size());
        for (int frame = 0; frame < tapeLength; ++frame)
        {
            const auto stereo = audio[static_cast<std::size_t>(frame)][0];
            check(close(stereo[0], 0.01f * static_cast<float>(frame)) && stereo[0] == stereo[1],
                  "Capture resampling or mono-to-stereo duplication failed");
        }
        check(audio[static_cast<std::size_t>(tapeLength)][0] == Stereo{}, "Capture overshot the tape interval");
        {
            TapeStream player(storage, origin, 0, rate);
            player.setLevels(unity());
            std::array<float, 20> left {};
            std::array<float, 20> right {};
            player.process(nullptr, nullptr, left.data(), right.data(), 9);
            player.process(nullptr, nullptr, left.data() + 9, right.data() + 9, 5);
            for (int i = 0; i < 14 && static_cast<double>(i) * step <= tapeLength - 1; ++i)
            {
                const auto frame = static_cast<std::size_t>(i);
                check(close(left[frame], input[frame]) && left[frame] == right[frame],
                      "Playback conversion changed with device block boundaries");
            }
            player.finish();
        }
    }
}

constexpr double toneRadiansPerFrame = 6.283185307179586 * 300.0 / projectRate;

void writeTone(TrackStorage& storage, FrameIndex start, std::size_t blocks)
{
    std::array<TapeFrame, diskBlockFrames> data {};
    storage.beginTake(start, 1);
    for (std::size_t block = 0; block < blocks; ++block)
    {
        for (std::size_t i = 0; i < data.size(); ++i)
        {
            const auto phase = static_cast<double>(block * data.size() + i) * toneRadiansPerFrame;
            data[i][0] = { static_cast<float>(0.25 * std::sin(phase)), static_cast<float>(0.20 * std::cos(phase)) };
        }
        storage.append(data.data(), data.size());
    }
    storage.finishTake(true);
}

void varispeed(const fs::path& folder)
{
    TrackStorage storage(folder);
    constexpr FrameIndex origin = 146543007;
    constexpr double deviceRate = 44100.0;
    constexpr std::size_t block = 257;
    constexpr std::size_t count = 8;
    for (const auto ratio : { minimumTapeSpeed, maximumTapeSpeed })
    {
        writeTone(storage, origin, 4);
        {
            const auto step = ratio * projectRate / deviceRate;
            TapeStream recorder(storage, static_cast<double>(origin), 2, deviceRate);
            auto levels = unity();
            levels.recordGain[1] = 1.0f;
            recorder.setLevels(levels);
            recorder.setSpeedRatio(ratio);
            for (std::size_t k = 0; k < count; ++k)
            {
                std::array<float, block> inLeft {}, inRight {}, outLeft {}, outRight {};
                for (std::size_t i = 0; i < block; ++i)
                {
                    const auto phase = step * static_cast<double>(k * block + i) * toneRadiansPerFrame;
                    inLeft[i] = static_cast<float>(0.25 * std::sin(phase));
                    inRight[i] = static_cast<float>(0.20 * std::cos(phase));
                }
                recorder.process(inLeft.data(), inRight.data(), outLeft.data(), outRight.data(), block);
                for (std::size_t i = 0; i < block; ++i)
                    check(std::abs(outLeft[i] - inLeft[i]) < 0.00006f && std::abs(outRight[i] - inRight[i]) < 0.00006f,
                          "Reference playback and input fell out of alignment at the recording speed");
            }
            check(std::abs(recorder.positionFrames() - static_cast<double>(origin) - step * block * count) < 1e-6,
                  "Device rate and tape speed did not produce the expected tape position");
            recorder.finish();
            const auto expectedFrames = static_cast<FrameIndex>(step * (block * count - 1)) + 1;
            check(recorder.positionFrames() == static_cast<double>(origin + expectedFrames),
                  "Varispeed did not affect recorded tape length");
        }

        for (const double playbackRatio : { 1.0, ratio == minimumTapeSpeed ? maximumTapeSpeed : minimumTapeSpeed })
        {
            TapeStream player(storage, static_cast<double>(origin) + 0.5, 0, projectRate);
            auto levels = unity();
            levels.playback = 3;
            levels.playbackGain[1] = 1.0f;
            player.setLevels(levels);
            player.setSpeedRatio(playbackRatio);
            std::array<float, 1024> left {}, right {};
            player.process(nullptr, nullptr, left.data(), right.data(), left.size());
            for (std::size_t i = 0; i < left.size(); ++i)
            {
                const auto phase = (0.5 + static_cast<double>(i) * playbackRatio) * toneRadiansPerFrame;
                check(std::abs(left[i] - 0.50 * std::sin(phase)) < 0.00025
                          && std::abs(right[i] - 0.40 * std::cos(phase)) < 0.00025,
                      "Overdub did not align in both stereo channels at a different playback speed");
            }
            player.finish();
        }
    }
}

void speedSweep(const fs::path& folder)
{
    TrackStorage storage(folder);
    constexpr std::size_t length = 1800;
    constexpr std::size_t warmup = 79;
    constexpr FrameIndex origin = 17;
    double phase = 0.0;
    const auto expectedSpeed = [warmup](std::size_t i)
    {
        return i < warmup ? minimumTapeSpeed
                          : maximumTapeSpeed + (minimumTapeSpeed - maximumTapeSpeed)
                                * std::exp(-static_cast<double>(i - warmup + 1) / (0.020 * projectRate));
    };
    std::array<float, length> input {};
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        input[i] = static_cast<float>(phase * 0.0002);
        phase += expectedSpeed(i);
    }
    const auto finalPhase = phase;

    TapeStream recorder(storage, static_cast<double>(origin), 1, projectRate);
    recorder.setLevels(unity());
    recorder.setSpeedRatio(minimumTapeSpeed);
    recorder.process(input.data(), nullptr, nullptr, nullptr, warmup);
    recorder.setSpeedRatio(maximumTapeSpeed);
    recorder.setPaused(true);
    const auto heldPosition = recorder.positionFrames();
    const std::array<float, 5> ignored { 1, 1, 1, 1, 1 };
    recorder.process(ignored.data(), nullptr, nullptr, nullptr, ignored.size());
    check(recorder.positionFrames() == heldPosition, "Changing speed moved the held tape");
    recorder.setPaused(false);
    recorder.process(input.data() + warmup, nullptr, nullptr, nullptr, 421);
    recorder.process(input.data() + warmup + 421, nullptr, nullptr, nullptr, length - warmup - 421);
    check(std::abs(recorder.positionFrames() - static_cast<double>(origin) - finalPhase) < 1e-8,
          "Speed ramp did not integrate continuously across blocks");
    recorder.finish();
    std::array<TapeFrame, diskBlockFrames> audio {};
    storage.read(origin, audio.data(), audio.size());
    for (std::size_t i = 0; i < audio.size(); ++i)
        check(close(audio[i][0][0], static_cast<float>(static_cast<double>(i) * 0.0002))
                  && audio[i][0][0] == audio[i][0][1],
              "Recording at changing speed used the wrong interpolation interval");
}

void bufferWrap(const fs::path& folder)
{
    constexpr FrameIndex start = 123;
    constexpr int block = 256;
    constexpr int cycles = 300;
    TrackStorage storage(folder);
    writeConstant(storage, start, block * cycles, 2, { 0.25f, -0.125f });

    TapeStream stream(storage, start, 1, projectRate);
    StreamLevels levels;
    levels.playback = 2;
    levels.playbackGain[1] = levels.recordGain[0] = 1.0f;
    stream.setLevels(levels);
    std::array<float, block> input {};
    std::array<float, block> left {};
    std::array<float, block> right {};
    for (int cycle = 0; cycle < cycles; ++cycle)
    {
        input.fill(static_cast<float>(cycle) / cycles);
        stream.process(input.data(), nullptr, left.data(), right.data(), block);
        check(stream.status() == StreamStatus::running
                  && left.front() == 0.25f && right.back() == -0.125f,
              "A continuously streaming block ran out of prepared audio");
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
    stream.finish();
    check(stream.status() == StreamStatus::running && stream.positionFrames() == start + block * cycles,
          "Streaming capture stopped early or lost its queued tail");

    std::array<TapeFrame, block> read {};
    for (int cycle = 0; cycle < cycles; ++cycle)
    {
        storage.read(start + block * cycle, read.data(), read.size());
        const auto expected = static_cast<float>(cycle) / cycles;
        for (const auto& frame : read)
            check(frame[0] == Stereo{ expected, expected } && frame[1] == Stereo{ 0.25f, -0.125f },
                  "A queue wrap changed capture ordering or affected the unarmed track");
    }
}

void standby(const fs::path& folder)
{
    TrackStorage storage(folder);
    writeConstant(storage, 8, 8, 1, { -0.5f, -0.25f });
    {
        TapeStream cancelled(storage, 10, 1, projectRate);
        cancelled.setPaused(true);
        cancelled.process(nullptr, nullptr, nullptr, nullptr, 64);
        cancelled.finish();
        check(!storage.hasInterruptedTake() && !fs::exists(folder / "take-2"),
              "Cancelling standby should not publish a take");
    }

    TapeStream stream(storage, 10, 1, projectRate);
    auto levels = unity();
    levels.monitor = 1;
    stream.setLevels(levels);
    stream.setPaused(true);
    const std::array<float, 3> initial { 0.25f, 0.25f, 0.25f };
    const std::array<float, 2> resumed { 0.5f, 0.5f };
    const std::array<float, 3> pausedSamples { 0.75f, 0.75f, 0.75f };
    std::array<float, 3> outLeft {}, outRight {};
    stream.process(pausedSamples.data(), nullptr, outLeft.data(), outRight.data(), 3);
    check(stream.positionFrames() == 10 && outLeft == pausedSamples && outRight == pausedSamples,
          "Record standby should monitor mono input while tape is stationary");
    stream.setPaused(false);
    stream.process(initial.data(), nullptr, nullptr, nullptr, 3);
    stream.setPaused(true);
    stream.process(pausedSamples.data(), nullptr, nullptr, nullptr, 3);
    check(stream.positionFrames() == 13, "Pause moved the record head");
    stream.setPaused(false);
    stream.process(resumed.data(), nullptr, nullptr, nullptr, 2);
    stream.finish();

    std::array<TapeFrame, 7> recorded {};
    storage.read(9, recorded.data(), recorded.size());
    const std::array<float, 7> expected { -0.5f, 0.25f, 0.25f, 0.25f, 0.5f, 0.5f, -0.5f };
    for (std::size_t i = 0; i < expected.size(); ++i)
        check(recorded[i][0][0] == expected[i], "Paused audio leaked into a take or displaced existing audio");
}

void monitoring(const fs::path& folder)
{
    LiveMonitor monitor;
    StreamLevels levels;
    levels.monitor = 1 | 4;
    levels.recordGain[0] = 0.5f;
    levels.recordGain[1] = 1.0f;
    levels.recordGain[2] = 0.25f;
    levels.masterGain = 0.5f;
    monitor.setLevels(levels);
    std::array<float, 8192> left, right, outLeft {}, outRight {};
    left.fill(0.5f);
    right.fill(-0.25f);
    monitor.process(left.data(), right.data(), outLeft.data(), outRight.data(), static_cast<int>(left.size()), projectRate);
    check(close(outLeft.back(), 0.1875f) && close(outRight.back(), -0.09375f),
          "Idle stereo monitor did not respect arm routing, record gain and master gain");
    const auto meters = monitor.meters();
    check(close(meters[0][0], 0.25f) && meters[1] == Stereo{} && close(meters[trackCount][0], 0.1875f),
          "Live meters did not follow monitored channels");

    TrackStorage storage(folder);
    writeConstant(storage, 0, 3, 2, { 0.25f, 0.125f });
    TapeStream playing(storage, 0, 0, projectRate);
    levels.playback = 2;
    levels.playbackGain[1] = 1.0f;
    playing.setLevels(levels);
    playing.process(left.data(), right.data(), outLeft.data(), outRight.data(), 2);
    check(close(outLeft[1], 0.3125f) && close(outRight[1], -0.03125f),
          "TAP and live LINE did not sum before master gain");
    playing.finish();

    levels.muted = 1 | 2;
    monitor.setLevels(levels);
    monitor.process(left.data(), right.data(), outLeft.data(), outRight.data(), 1, projectRate);
    check(close(outLeft[0], 0.0625f), "Mute did not remove the LINE track from monitoring");

    TapeStream mutedPlayback(storage, 0, 0, projectRate);
    mutedPlayback.setLevels(levels);
    mutedPlayback.process(left.data(), right.data(), outLeft.data(), outRight.data(), 1);
    check(close(outLeft[0], 0.0625f), "Mute did not remove the recorded track from playback");
    mutedPlayback.finish();

    TapeStream mutedCapture(storage, 0, 1, projectRate);
    mutedCapture.setLevels(levels);
    mutedCapture.process(left.data(), right.data(), outLeft.data(), outRight.data(), 2);
    mutedCapture.finish();
    TapeFrame captured {};
    storage.read(0, &captured, 1);
    check(close(captured[0][0], 0.25f), "Muting monitoring must preserve the recorded input");
}

void routedInputs(const fs::path& folder)
{
    TrackStorage storage(folder);
    const std::array<float, 3> first { 0.25f, 0.5f, 0.75f };
    const std::array<float, 3> second { -0.25f, -0.5f, -0.75f };
    const std::array<float, 3> mono { 0.125f, 0.25f, 0.375f };
    TrackInputs inputs {};
    inputs[0] = { first.data(), second.data() };
    inputs[7] = { mono.data(), nullptr };

    auto levels = unity();
    levels.monitor = 1 | 128;
    levels.recordGain[7] = 0.5f;
    std::array<float, 3> left {}, right {};
    TapeStream recorder(storage, 0, levels.monitor, 24000.0);
    recorder.setLevels(levels);
    recorder.process(inputs, left.data(), right.data(), 1);
    inputs[0] = { first.data() + 1, second.data() + 1 };
    inputs[7] = { mono.data() + 1, nullptr };
    recorder.process(inputs, left.data() + 1, right.data() + 1, 2);
    check(left[1] == 0.625f && right[1] == -0.375f, "Monitor did not sum the assigned inputs");
    const auto peaks = recorder.meters();
    check(peaks[0] == Stereo{ 0.75f, 0.75f } && peaks[7] == Stereo{ 0.1875f, 0.1875f },
          "Meters did not reflect the individual routes");
    recorder.finish();

    std::array<TapeFrame, 5> stored {};
    storage.read(0, stored.data(), stored.size());
    check(stored[1][0] == Stereo{ 0.375f, -0.375f }
              && stored[1][7] == Stereo{ 0.09375f, 0.09375f }
              && stored[1][1] == Stereo{}, "Resampled capture crossed routes or lost stereo");

    LiveMonitor idle;
    levels.monitor = 128;
    idle.setLevels(levels);
    idle.process(inputs, left.data(), right.data(), 2, projectRate);
    const auto idlePeaks = idle.meters();
    check(left[1] == right[1] && left[1] > 0.0f && idlePeaks[0] == Stereo{},
          "Stopped monitoring used a route outside the monitor mask");
}

void stereoBounce(const fs::path& folder)
{
    TrackStorage storage(folder);
    constexpr TrackMask sources = 1 | 2;
    constexpr TrackMask ordinaryPlayback = 4;
    constexpr TrackMask destination = 8;
    constexpr TrackMask line = 16;
    constexpr FrameIndex start = 20;

    std::array<TapeFrame, 9> original {};
    for (std::size_t frame = 0; frame < original.size(); ++frame)
    {
        original[frame][0] = { static_cast<float>(frame) / 16.0f, -0.25f };
        original[frame][1] = { 0.125f, static_cast<float>(frame) / 16.0f };
        original[frame][2] = { -0.125f, 0.375f };
        original[frame][3] = { 0.75f, 0.75f };
    }
    storage.beginTake(start, sources | ordinaryPlayback | destination);
    storage.append(original.data(), original.size());
    storage.finishTake(true);

    const auto rejects = [&](double at, BounceRouting routing)
    {
        try
        {
            TapeStream invalid(storage, at, destination, projectRate, routing);
        }
        catch (const std::invalid_argument&)
        {
            return true;
        }
        return false;
    };
    check(rejects(start, { destination, destination }), "The destination could feed its own bounce");
    check(rejects(start + original.size(), { sources, destination }), "Bounce accepted exhausted sources");
    check(!storage.hasInterruptedTake(), "An invalid bounce opened a pending take");

    {
        TapeStream stream(storage, start + 1, destination | line, 24000.0, { sources, destination });
        auto levels = unity();
        levels.playback = sources | ordinaryPlayback | destination;
        levels.monitor = line;
        levels.playbackGain[1] = 0.5f;
        levels.playbackGain[2] = 1.0f;
        levels.recordGain[3] = 0.5f;
        levels.recordGain[4] = 1.0f;
        levels.masterGain = 0.5f;
        stream.setLevels(levels);
        stream.setSpeedRatio(1.15);
        stream.setPaused(true);
        constexpr std::array<float, 2> external { 0.25f, 0.25f };
        TrackInputs inputs {};
        inputs[4] = { external.data(), nullptr };
        float left = 0.0f, right = 0.0f;
        stream.process(inputs, &left, &right, 1);
        check(stream.positionFrames() == start + 1 && left == 0.125f && right == 0.125f,
              "Standby advanced tape or leaked playback into LINE monitoring");

        stream.setPaused(false);
        stream.process(inputs, &left, &right, 1);
        check(left == 0.125f && right == 0.203125f, "Master monitoring omitted a source or included the old destination");
        stream.process(inputs, nullptr, nullptr, 2);
        check(stream.meters()[3][0] > 0.0f, "Destination meter did not show bounce capture");
        stream.finish();
        check(stream.status() == StreamStatus::running && stream.positionFrames() == start + 6,
              "The bounced interval was misaligned");
    }

    TrackStorage reopened(folder);
    std::array<TapeFrame, 9> result {};
    reopened.read(start, result.data(), result.size());
    for (std::size_t frame = 0; frame < result.size(); ++frame)
    {
        for (std::size_t track = 0; track < 3; ++track)
            check(result[frame][track] == original[frame][track], "Bounce modified a playback track");
        const bool recorded = frame >= 1 && frame < 6;
        const Stereo remixed { (original[frame][0][0] + original[frame][1][0] * 0.5f) * 0.5f,
                               (original[frame][0][1] + original[frame][1][1] * 0.5f) * 0.5f };
        check(result[frame][3] == (recorded ? remixed : original[frame][3]),
              "Bounce lost stereo, used another bus, slipped a frame or changed adjacent audio");
        check(result[frame][4] == (recorded ? Stereo{ 0.25f, 0.25f } : Stereo{}),
              "Concurrent LINE recording received the wrong source");
    }

    const auto end = tapeFrameCount - 2;
    writeConstant(reopened, end, 2, 1, { 0.5f, -0.125f });
    TapeStream ending(reopened, end, destination, 24000.0, { 1, destination });
    auto endingLevels = unity();
    endingLevels.recordGain[3] = 1.0f;
    ending.setLevels(endingLevels);
    ending.process(TrackInputs{}, nullptr, nullptr, 2);
    ending.finish();
    check(ending.status() == StreamStatus::endOfTape && ending.positionFrames() == tapeEnd,
          "A bounce at the physical end did not finalize");
    reopened.read(end, result.data(), 2);
    check(result[0][3] == Stereo{ 0.5f, -0.125f } && result[1][3] == result[0][3],
          "The final bounce frame was lost");
}

void channelDsp()
{
    constexpr double pi = 3.14159265358979323846;
    for (std::size_t band = 0; band < eqFrequencies.size(); ++band)
        for (const float dB : { -12.0f, 12.0f })
        {
            ChannelSettings settings;
            settings.eqDb[band] = dB;
            ChannelProcessor eq;
            eq.configure(settings, projectRate);
            double inputEnergy = 0.0, outputEnergy = 0.0;
            for (int frame = 0; frame < 12000; ++frame)
            {
                const auto input = static_cast<float>(std::sin(2.0 * pi * eqFrequencies[band] * frame / projectRate));
                const auto output = eq.tape({ input, 0.0f });
                check(output[1] == 0.0f, "EQ leaked across stereo channels");
                if (frame >= 6000)
                {
                    inputEnergy += input * input;
                    outputEnergy += output[0] * output[0];
                }
            }
            check(std::abs(10.0 * std::log10(outputEnergy / inputEnergy) - dB) < 0.1,
                  "An EQ band missed its advertised center gain");
        }

    ChannelSettings controls;
    controls.trim = 1.0f;
    ChannelProcessor preamp;
    preamp.configure(controls, projectRate);
    const auto boosted = preamp.line({ 0.025f, -0.025f }, false);
    check(close(boosted[0], 0.025f * std::pow(10.0f, 24.0f / 20.0f)) && boosted[0] == -boosted[1],
          "TRIM did not apply its expected small-signal gain");
    const auto saturated = preamp.line({ 1.0f, -1.0f }, false);
    check(saturated[0] > 1.0f && saturated[0] < 2.0f && saturated[0] == -saturated[1],
          "Overload did not apply bounded soft clipping");
    check(preamp.tape({ 0.25f, -0.5f }) == Stereo{ 0.25f, -0.5f }, "TRIM colored tape playback");

    controls.trim = 0.5f;
    controls.pan = 1.0f;
    controls.eqDb.back() = 12.0f;
    ChannelProcessor lowRate;
    lowRate.configure(controls, 8000.0);
    const auto mono = lowRate.line({ 0.5f, 0.5f }, true);
    check(mono[0] == 0.0f && close(mono[1], 0.5f * std::sqrt(2.0f)),
          "Mono panning or the low-rate EQ bypass was incorrect");
    check(lowRate.tape({ 0.5f, -0.25f }) == Stereo{ 0.0f, -0.25f }, "Stereo PAN cross-fed or boosted a channel");

    controls.pan = -1.0f;
    controls.eqDb.fill(12.0f);
    lowRate.configure(controls, 8000.0);
    check(lowRate.tape({ 0.1f, 0.1f })[0] < 0.01f, "A change in PAN jumped straight to its target");
    for (int frame = 0; frame < 5000; ++frame)
    {
        if (frame % 32 == 0)
        {
            controls.eqDb.fill(frame % 64 == 0 ? -12.0f : 12.0f);
            lowRate.configure(controls, 8000.0);
        }
        const auto out = lowRate.tape({ 0.2f, -0.2f });
        check(std::isfinite(out[0]) && std::isfinite(out[1]) && std::abs(out[0]) < 10.0f,
              "EQ became unstable under rapid changes at a low device rate");
    }
}

void channelRouting(const fs::path& folder)
{
    TrackStorage storage(folder);
    writeConstant(storage, 0, 8, 1, { 0.25f, -0.25f });
    TapeStream stream(storage, 0, 2 | 4, projectRate, { 1, 2 });
    auto levels = unity();
    levels.playback = 1;
    levels.monitor = 4;
    levels.recordGain[1] = levels.recordGain[2] = 1.0f;
    levels.channels[0].trim = 1.0f;
    levels.channels[0].pan = -1.0f;
    levels.channels[0].eqDb[0] = 6.0f;
    levels.channels[1].pan = 1.0f;
    levels.channels[2].trim = 0.0f;
    stream.setLevels(levels);

    const std::array<float, 4> mono { 0.5f, 0.5f, 0.5f, 0.5f };
    TrackInputs inputs {};
    inputs[2] = { mono.data(), nullptr };
    std::array<float, 4> left {}, right {};
    stream.process(inputs, left.data(), right.data(), 4);
    stream.finish();

    std::array<TapeFrame, 4> result {};
    storage.read(0, result.data(), result.size());
    const auto lineLevel = 0.5f * std::pow(10.0f, -18.0f / 20.0f);
    for (std::size_t frame = 0; frame < result.size(); ++frame)
    {
        check(result[frame][0] == Stereo{ 0.25f, -0.25f }, "Mixer processing altered the source tape");
        check(result[frame][1][1] == 0.0f && result[frame][1][0] > 0.25f && result[frame][1][0] < 0.3f,
              "RMX bounce missed source EQ/PAN or used destination processing");
        check(close(result[frame][2][0], lineLevel) && result[frame][2][0] == result[frame][2][1],
              "LINE capture did not print its independent TRIM settings");
        check(close(left[frame], result[frame][1][0] + lineLevel) && close(right[frame], lineLevel),
              "Monitoring and recording used different channel processing");
    }
}

void tapePlaybackDsp()
{
    TapeSettings settings;
    settings.wow = settings.flutter = 1.0f;
    TapePlayback motion;
    motion.configure(settings);
    bool shifted = false;
    for (int i = 0; i < projectRate; ++i)
    {
        const auto sample = 0.25f * std::sin(static_cast<float>(i) * 0.2f);
        TapeFrame frame {};
        frame[0] = { sample, -sample };
        frame[7] = { sample, -sample };
        motion.process(frame);
        check(frame[0] == frame[7] && frame[0][0] == -frame[0][1],
              "Wow or flutter changed the phase relationship between tracks or sides");
        shifted = shifted || !close(frame[0][0], sample);
    }
    check(shifted, "Wow and flutter did not modulate tape playback");

    TapePlayback dark;
    settings = {};
    settings.rolloff = 1.0f;
    dark.configure(settings);
    TapePlayback noisy;
    settings = {};
    settings.hiss = 1.0f;
    noisy.configure(settings);
    double noiseEnergy = 0.0;
    bool separateSides = false;
    for (int i = 0; i < 4096; ++i)
    {
        const float high = i % 2 == 0 ? 0.5f : -0.5f;
        TapeFrame frame {};
        frame[0] = { high, 0.25f };
        dark.process(frame);
        if (i > 4090)
            check(std::abs(frame[0][0]) < 0.12f && close(frame[0][1], 0.25f),
                  "Roll-off missed the high band or attenuated DC");
        frame = {};
        noisy.process(frame);
        check(std::abs(frame[0][0]) <= 0.0086f, "Hiss exceeded its bounded level");
        noiseEnergy += frame[0][0] * frame[0][0];
        separateSides = separateSides || frame[0][0] != frame[0][1];
    }
    check(noiseEnergy > 0.01 && separateSides, "Hiss did not produce independent stereo noise");
}

void tapeRackParameters()
{
    TapeSettings defaults;
    defaults.wow = defaults.flutter = defaults.hiss = 1.0f;
    auto altered = defaults;
    altered.wowRate = 0.9f;
    altered.flutterRate = 0.1f;
    altered.hissTone = 1.0f;
    TapePlayback reference, adjusted;
    reference.configure(defaults);
    adjusted.configure(altered);
    bool moved = false, changedNoise = false;
    for (int i = 0; i < 4096; ++i)
    {
        TapeFrame frame {};
        frame[0][0] = 0.5f * std::sin(0.25f * static_cast<float>(i));
        auto other = frame;
        reference.process(frame);
        adjusted.process(other);
        moved = moved || std::abs(frame[0][0] - other[0][0]) > 0.03f;
        changedNoise = changedNoise || frame[1][0] != other[1][0];
        check(std::abs(other[1][0]) <= 0.0086f, "Bright hiss exceeded the tape noise limit");
    }
    check(moved && changedNoise, "Rack rate or hiss tone did not affect playback");

    std::array<TapeFrame, 4> warm {};
    warm[0][0][0] = 0.6f;
    warm[1][0][0] = -0.8f;
    warm[2][0][0] = 0.6f;
    auto bright = warm;
    TapeSaturation(0.8f, 0.0f).process(warm.data(), warm.size(), 1);
    TapeSaturation(0.8f, 1.0f).process(bright.data(), bright.size(), 1);
    check(warm != bright, "Saturation tone did not affect the stored generation");
}

void tapeGenerations(const fs::path& folder)
{
    TrackStorage storage(folder);
    writeConstant(storage, 0, 12, 1 | 2, { 0.75f, -0.5f });
    TapeSettings settings;
    settings.saturation = 1.0f;
    settings.hiss = 1.0f;
    auto levels = unity();
    levels.playback = 0;
    levels.monitor = 1;
    const std::array<float, 4> input { 0.75f, 0.75f, 0.75f, 0.75f };
    std::array<float, 4> out {};
    {
        TapeStream recording(storage, 2, 1, projectRate, {}, settings);
        recording.setLevels(levels);
        recording.process(input.data(), nullptr, out.data(), nullptr, 4);
        check(out == input && recording.positionFrames() == 6.0,
              "Tape processing altered the live LINE monitor or the tape position");
        recording.finish();
    }

    std::array<TapeFrame, 12> stored {};
    storage.read(0, stored.data(), stored.size());
    const auto recorded = stored[2][0][0];
    check(recorded < 0.4f && recorded > 0.25f && recorded == stored[2][0][1],
          "Tape saturation was not printed to the new recording");
    check(stored[1][0] == Stereo{ 0.75f, -0.5f } && stored[6][0] == stored[1][0]
              && stored[3][1] == stored[1][0], "Recording recolored existing tape outside the take");

    settings.hiss = 0.0f;
    {
        TapeStream playback(storage, 2, 0, projectRate, {}, settings);
        playback.setLevels(unity());
        playback.process(nullptr, nullptr, out.data(), nullptr, 4);
        check(out[0] == recorded, "Playback applied the record saturation a second time");
        playback.finish();
    }

    settings.wow = settings.flutter = settings.hiss = settings.rolloff = 1.0f;
    TapePlayback reference;
    reference.configure(settings);
    std::array<TapeFrame, 4> expected {};
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        auto source = stored[i + 2];
        reference.process(source);
        expected[i][1] = source[0];
    }
    TapeSaturation saturate(settings.saturation);
    saturate.process(expected.data(), 2, 2);
    saturate.process(expected.data() + 2, 2, 2);
    {
        TapeStream bounce(storage, 2, 2, projectRate, { 1, 2 }, settings);
        levels = unity();
        levels.recordGain[1] = 1.0f;
        bounce.setLevels(levels);
        bounce.setPaused(true);
        bounce.process(TrackInputs{}, out.data(), nullptr, 4);
        check(out == std::array<float, 4>{} && bounce.positionFrames() == 2.0,
              "Paused tape generated hiss or moved");
        bounce.setPaused(false);
        bounce.process(TrackInputs{}, out.data(), nullptr, 4);
        check(bounce.positionFrames() == 6.0, "Wow and flutter moved the shared tape coordinate");
        bounce.finish();
    }
    std::array<TapeFrame, 4> bounced {};
    storage.read(2, bounced.data(), bounced.size());
    for (std::size_t i = 0; i < bounced.size(); ++i)
        check(bounced[i][1] == expected[i][1] && bounced[i][0] == stored[i + 2][0],
              "Bounce missed playback coloration or saturated its source again");
}

void hallEffect(const fs::path& folder)
{
    HallReverb reverb;
    reverb.prepare(projectRate);
    reverb.configure(1.5f, 8.0f, 1.0f, false);
    for (int i = 0; i < 4800; ++i)
        check(reverb.process({}) == Stereo{}, "Hall produced noise without excitation");
    check(reverb.process({ 1.0f, 0.0f }) == Stereo{}, "Hall returned a dry impulse");
    std::array<double, 2> energy {};
    for (int i = 0; i < 48000; ++i)
    {
        if ((i % 128) == 0)
            reverb.configure(1.5f, 8.0f, static_cast<float>(i) / 48000.0f, false);
        const auto wet = reverb.process({});
        for (std::size_t side = 0; side < wet.size(); ++side)
        {
            check(std::isfinite(wet[side]) && std::abs(wet[side]) < 1.0f,
                  "Quality sweep destabilized the hall");
            energy[side] += static_cast<double>(wet[side]) * wet[side];
        }
    }
    check(energy[0] > 0.01 && energy[1] > 0.0001, "Hall lacked a stereo decay");

    HallReverb quiet;
    quiet.prepare(projectRate);
    quiet.configure(1.5f, 8.0f, 0.0f, false);
    float quietPeak = 0.0f;
    for (int i = 0; i < 20000; ++i)
    {
        const auto wet = quiet.process({ i >= 4800 && i < 5300 ? 0.0012f : 0.0f, 0.0f });
        quietPeak = std::max(quietPeak, std::max(std::abs(wet[0]), std::abs(wet[1])));
    }
    check(quietPeak > 0.000035f, "Minimum Hall Quality swallowed a quiet signal");

    EffectsBus hall;
    hall.prepare(projectRate);
    FxRackSettings settings;
    std::array<Track, trackCount> tracks {};
    settings.routing.returns[0] = 1;
    settings.hallBypassed = false;
    settings.hallQuality = 1.0f;
    tracks[0].sends[0] = tracks[1].sends[0] = 1.0f;
    hall.publish(settings, tracks);
    hall.beginBlock();
    FxSends sum {};
    hall.send(1, { 1.0f, -1.0f }, sum);
    check(sum == FxSends{}, "Hall return could feed its own send");
    hall.send(0, { 0.25f, -0.25f }, sum);
    check(sum[0] == Stereo{ 0.25f, -0.25f }, "Hall send did not use the post-fader sample");

    TrackStorage storage(folder);
    writeConstant(storage, 0, 4096, 1, { 0.25f, 0.0f });
    TapeStream play(storage, 0.0, 0, projectRate);
    auto levels = unity();
    levels.playbackGain[0] = 0.5f;
    levels.recordGain[1] = 1.0f;
    play.setLevels(levels);
    std::array<float, 4096> left {}, right {};
    play.process(TrackInputs{}, left.data(), right.data(), static_cast<int>(left.size()), &hall);
    check(left.back() == 0.125f && right.back() == 0.0f, "Hall appeared in the master without a LINE return");
    play.finish();

    // The same bus is still running on the stopped monitor, and the return
    // can be captured without a physical input.
    levels.playback = 0;
    levels.monitor = 2;
    LiveMonitor monitor;
    monitor.setLevels(levels);
    monitor.process(TrackInputs{}, left.data(), right.data(), 64, projectRate, &hall);
    check(monitor.meters()[1][0] > 0.0f, "Stopping tape cut off the Hall tail");
    TapeStream print(storage, 0.0, 2, projectRate);
    print.setLevels(levels);
    print.process(TrackInputs{}, left.data(), right.data(), 128, &hall);
    print.finish();
    std::array<TapeFrame, 128> captured {};
    storage.read(0, captured.data(), captured.size());
    check(std::any_of(captured.begin(), captured.end(), [](const TapeFrame& frame)
        { return frame[1] != Stereo{}; }), "Hall return could not be recorded to tape");
}

void bbdEffect(const fs::path& folder)
{
    for (const auto time : { 60.0f, 250.0f })
    {
        BbdDelay echo;
        echo.configure(time, 1.0f, true);
        const auto samples = static_cast<int>(time * 48.0f);
        for (int i = 0; i < samples - 1; ++i)
            check(echo.process(i == 0 ? 1.0f : 0.0f) == 0.0f, "Delay leaked before its first tap");
        echo.process(0.0f);
        check(echo.process(0.0f) > 0.05f, "Delay time missed its endpoint");
        float repeat = 0.0f;
        for (int i = 0; i < samples + 16; ++i)
            repeat = std::max(repeat, std::abs(echo.process(0.0f)));
        check(repeat > 0.005f && repeat < 0.3f, "Fixed feedback did not give a bounded repeat");
    }

    BbdDelay bright, dark;
    bright.configure(60.0f, 1.0f, true);
    dark.configure(60.0f, 0.0f, true);
    double highEnergy = 0.0, lowEnergy = 0.0;
    for (int i = 0; i < 10000; ++i)
    {
        const auto input = 0.5f * std::sin(static_cast<float>(i) * 1.05f);
        const auto clean = bright.process(input), coloured = dark.process(input);
        highEnergy += clean * clean;
        lowEnergy += coloured * coloured;
    }
    check(lowEnergy < highEnergy * 0.08, "Reduced Quality did not darken the delay");

    BbdDelay sweep;
    sweep.configure(60.0f, 1.0f, true);
    float last = 0.0f;
    int crossings = 0;
    for (int i = 0; i < 14000; ++i)
    {
        if (i == 10000)
            sweep.configure(250.0f, 1.0f, true);
        const auto out = sweep.process(0.5f * std::sin(0.131f * static_cast<float>(i)));
        if (i >= 10000 && last < 0.0f && out >= 0.0f)
            ++crossings;
        last = out;
    }
    check(crossings > 8 && crossings < 35, "Time sweep did not bend the pitch downward");
    sweep.configure(250.0f, 1.0f, false);
    for (int i = 0; i < 20000; ++i)
        last = sweep.process(1.0f);
    check(last == 0.0f, "Power off did not mute the wet return");

    EffectsBus bus;
    bus.prepare(projectRate);
    FxRackSettings fx;
    fx.routing.returns[0] = 1;
    fx.routing.returns[1] = 2;
    fx.delayEnabled = true;
    fx.delayTime = 60.0f;
    fx.delayQuality = 1.0f;
    std::array<Track, trackCount> tracks {};
    tracks[0].sends[1] = 1.0f;
    tracks[1].sends = tracks[2].sends = { 1.0f, 1.0f };
    bus.publish(fx, tracks);
    bus.beginBlock();
    check(bus.returnMask() == (2 | 4), "Hall and Delay did not retain distinct returns");
    FxSends sum {};
    bus.send(1, { 1.0f, 1.0f }, sum);
    bus.send(2, { 1.0f, 1.0f }, sum);
    check(sum == FxSends{}, "A return fed the effect loop");
    bus.send(0, { 1.0f, -1.0f }, sum);
    bus.advance(sum);
    for (int i = 0; i < 2900; ++i)
    {
        bus.advance({});
        check(bus.output(2) == Stereo{}, "Opposite polarity stereo did not cancel at the mono input");
    }
    sum = {};
    bus.send(0, { 1.0f, 0.0f }, sum);
    bus.advance(sum);
    for (int i = 0; i < 2877; ++i)
        bus.advance({});

    TrackStorage storage(folder);
    TapeStream record(storage, 0.0, 4, projectRate);
    auto levels = unity();
    levels.monitor = 4;
    levels.recordGain[2] = 1.0f;
    record.setLevels(levels);
    record.process(TrackInputs{}, nullptr, nullptr, 32, &bus);
    record.finish();
    std::array<TapeFrame, 32> captured {};
    storage.read(0, captured.data(), captured.size());
    bool wet = false;
    for (const auto& frame : captured)
    {
        check(frame[2][0] == frame[2][1], "Mono delay was not duplicated on the stereo return");
        wet = wet || frame[2][0] > 0.01f;
    }
    check(wet, "Delay wet return could not be recorded");
}

void chorusEffect(const fs::path& folder)
{
    Chorus mono, fixed, wide;
    mono.configure(0.0f, 0.75f, 22.5f, 0.0f, false);
    fixed.configure(0.0f, 0.0f, 22.5f, 0.0f, false);
    wide.configure(1.0f, 0.75f, 22.5f, 0.0f, false);
    double modulation = 0.0, stereo = 0.0;
    for (int i = 0; i < 16000; ++i)
    {
        const auto input = 0.4f * std::sin(0.0576f * static_cast<float>(i));
        const auto narrowed = mono.process({ input, 0.0f });
        const auto still = fixed.process({ input, 0.0f });
        const auto spread = wide.process({ input, input });
        check(narrowed[0] == narrowed[1], "Width zero separated the chorus channels");
        modulation += std::abs(narrowed[0] - still[0]);
        stereo += std::abs(spread[0] - spread[1]);
    }
    check(modulation > 50.0 && stereo > 50.0, "Chorus missed mono movement or stereo width");

    wide.configure(1.0f, 1.0f, 5.0f, 0.75f, false);
    for (int i = 0; i < 24000; ++i)
    {
        const auto out = wide.process({ 0.6f, -0.3f });
        for (const auto value : out)
            check(std::isfinite(value) && std::abs(value) < 2.0f, "Flanger feedback was unstable");
    }
    wide.configure(1.0f, 1.0f, 5.0f, 0.75f, true);
    for (int i = 0; i < 24000; ++i)
        if (i > 23000)
            check(wide.process({ 1.0f, 1.0f }) == Stereo{}, "Bypass did not mute the chorus");
        else
            wide.process({ 1.0f, 1.0f });

    Chorus calibrated;
    calibrated.configure(0.0f, 0.0f, 22.5f, 0.0f, false);
    Stereo steady {};
    for (int i = 0; i < 2000; ++i)
        steady = calibrated.process({ 0.25f, 0.25f });
    check(close(steady[0], 0.2025f) && steady[0] == steady[1],
          "Chorus wet return missed its calibrated level");

    EffectsBus bus;
    bus.prepare(projectRate);
    FxRackSettings fx;
    fx.routing.returns[2] = 2;
    fx.routing.sends[1] = FxProcessor::chorus;
    fx.chorusBypassed = false;
    fx.chorusWidth = 1.0f;
    fx.chorusDepth = 0.0f;
    std::array<Track, trackCount> tracks {};
    tracks[0].sends[1] = 1.0f;
    bus.publish(fx, tracks);
    bus.beginBlock();
    for (int i = 0; i < 5000; ++i)
    {
        FxSends sends {};
        bus.send(0, { 0.5f, 0.0f }, sends);
        bus.advance(sends);
    }
    check(bus.returnMask() == 4 && bus.output(2)[0] > 0.2f && bus.output(2)[1] == 0.0f,
          "The FX 2 switch did not route a stereo chorus return");

    TrackStorage storage(folder);
    TapeStream record(storage, 0.0, 4, projectRate);
    auto levels = unity();
    levels.monitor = 4;
    levels.recordGain[2] = 1.0f;
    record.setLevels(levels);
    record.process(TrackInputs{}, nullptr, nullptr, 64, &bus);
    record.finish();
    TapeFrame captured {};
    storage.read(0, &captured, 1);
    check(captured[2][0] > 0.2f && captured[2][1] == 0.0f,
          "Chorus stereo separation was lost while printing the return");
}

void assignableFxRouting()
{
    EffectsBus bus;
    bus.prepare(projectRate);
    FxRackSettings fx;
    fx.routing.returns = { 1, 7, 2 };
    fx.routing.sends = { FxProcessor::chorus, FxProcessor::chorus };
    fx.chorusBypassed = false;
    fx.chorusDepth = 0.0f;
    fx.chorusFeedback = 0.0f;
    fx.delayEnabled = true;
    fx.delayTime = 60.0f;
    std::array<Track, trackCount> tracks {};
    tracks[0].sends = { 0.5f, 0.25f };
    tracks[1].sends = tracks[2].sends = tracks[7].sends = { 1.0f, 1.0f };
    bus.publish(fx, tracks);
    bus.beginBlock();
    check(bus.returnMask() == (2 | 4 | 128), "The three effects did not keep separate returns");

    FxSends sum {};
    for (const auto track : { 1u, 2u, 7u })
        bus.send(track, { 1.0f, 1.0f }, sum);
    check(sum == FxSends{}, "An assigned return allowed a feedback path");
    bus.send(0, { 0.4f, 0.4f }, sum);
    for (int i = 0; i < 2000; ++i)
        bus.advance(sum);
    check(close(bus.output(2)[0], 0.243f) && bus.output(2)[0] == bus.output(2)[1]
              && bus.output(1) == Stereo{} && bus.output(7) == Stereo{},
          "Both sends did not sum into the selected chorus");

    fx.routing.sends = { FxProcessor::delay, FxProcessor::off };
    bus.publish(fx, tracks);
    bus.beginBlock();
    sum = {};
    bus.send(0, { 0.4f, 0.4f }, sum);
    check(sum[1] == Stereo{}, "Off send remained connected");
    bus.advance(sum);
    check(close(bus.output(2)[0], 0.243f), "Reassigning a send cut off the previous processor's tail");
    for (int i = 0; i < 4000; ++i)
        bus.advance(sum);
    check(bus.output(7)[0] > 0.1f && bus.output(7)[0] == bus.output(7)[1]
              && bus.output(2) == Stereo{}, "FX 1 did not move to the independent Delay return");
    fx.routing.returns = { 7, 7, 20 };
    bus.publish(fx, tracks);
    bus.beginBlock();
    sum = {};
    bus.send(0, { 1.0f, 1.0f }, sum);
    check(bus.returnMask() == 128 && sum == FxSends{},
          "Duplicate or invalid return assignments were accepted");
}

void cassetteSnapshot(const fs::path& folder)
{
    TrackStorage source(folder / "original");
    writeConstant(source, 17000, 8, 1, { 0.25f, -0.5f });
    writeConstant(source, 17003, 2, 1, { -0.125f, 0.25f });
    writeConstant(source, 17008, 4, 2, {});
    check(source.recordedEnd() == 17012, "Silent recorded frames did not count toward export duration");
    source.beginTake(20000, 1);
    source.copyCommittedTo(folder / "snapshot");
    check(!fs::exists(folder / "snapshot" / "pending"), "Snapshot included an unpublished take");
    source.finishTake(false);

    TrackStorage copy(folder / "snapshot");
    check(copy.recordedEnd() == 17012, "Snapshot did not preserve the cassette endpoint");
    TapeStream render(copy, 0.0, 0, projectRate, {}, {}, true);
    render.setLevels(unity());
    std::array<float, diskBlockFrames> left {}, right {};
    for (int at = 0; at < 17012;)
    {
        const auto count = std::min(static_cast<int>(diskBlockFrames), 17012 - at);
        render.process(nullptr, nullptr, left.data(), right.data(), count);
        check(render.status() == StreamStatus::running, "Offline render exhausted the read-ahead buffer");
        for (int i = 0; i < count; ++i)
        {
            const int frame = at + i;
            const Stereo expected = frame >= 17003 && frame < 17005 ? Stereo{ -0.125f, 0.25f }
                : frame >= 17000 && frame < 17008 ? Stereo{ 0.25f, -0.5f } : Stereo{};
            check(left[static_cast<std::size_t>(i)] == expected[0]
                      && right[static_cast<std::size_t>(i)] == expected[1], "Offline snapshot differs from live tape data");
        }
        at += count;
    }
}

void tapeBoundary(const fs::path& folder)
{
    TrackStorage storage(folder);
    const auto origin = tapeFrameCount - 2;
    const std::array<float, 4> input { 0.25f, 0.75f, 1.0f, 1.0f };
    std::array<float, 4> out { 1.0f, 1.0f, 1.0f, 1.0f };
    TapeStream stream(storage, origin, 1, 24000.0);
    stream.setLevels(unity());
    stream.process(input.data(), nullptr, out.data(), nullptr, 4);
    stream.finish();
    check(stream.status() == StreamStatus::endOfTape && stream.positionFrames() == tapeEnd
              && out == std::array<float, 4>{}, "Recording did not stop cleanly at end of tape");
    std::array<TapeFrame, 4> audio {};
    storage.read(origin, audio.data(), audio.size());
    check(audio[0][0] == Stereo{ 0.25f, 0.25f } && audio[1][0] == Stereo{ 0.5f, 0.5f }
              && audio[2][0] == Stereo{}, "Boundary capture missed a project sample or extended past the tape");
}
}

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::cerr << "Expected one test suite name.\n";
        return 2;
    }
    try
    {
        TemporaryCassette cassette;
        const std::string_view suite(argv[1]);
        if (suite == "overwrite") overwrite(cassette.path);
        else if (suite == "failed-publish") failedPublish(cassette.path);
        else if (suite == "duplex") duplex(cassette.path);
        else if (suite == "sample-rates") sampleRates(cassette.path);
        else if (suite == "buffer-wrap") bufferWrap(cassette.path);
        else if (suite == "end-of-tape") tapeBoundary(cassette.path);
        else if (suite == "standby") standby(cassette.path);
        else if (suite == "monitoring") monitoring(cassette.path);
        else if (suite == "routed-inputs") routedInputs(cassette.path);
        else if (suite == "stereo-bounce") stereoBounce(cassette.path);
        else if (suite == "channel-dsp") channelDsp();
        else if (suite == "tape-playback-dsp") { tapePlaybackDsp(); tapeRackParameters(); }
        else if (suite == "tape-generations") tapeGenerations(cassette.path);
        else if (suite == "hall-reverb") hallEffect(cassette.path);
        else if (suite == "bbd-delay") bbdEffect(cassette.path);
        else if (suite == "stereo-chorus") chorusEffect(cassette.path);
        else if (suite == "assignable-fx") assignableFxRouting();
        else if (suite == "cassette-snapshot") cassetteSnapshot(cassette.path);
        else if (suite == "channel-routing") channelRouting(cassette.path);
        else if (suite == "varispeed") varispeed(cassette.path);
        else if (suite == "speed-sweep") speedSweep(cassette.path);
        else
        {
            std::cerr << "Unknown test suite: " << suite << '\n';
            return 2;
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
