#include "TapeStream.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

namespace tape
{
namespace
{
static_assert(std::atomic<float>::is_always_lock_free && std::atomic<double>::is_always_lock_free
              && std::atomic<std::uint64_t>::is_always_lock_free
              && std::atomic<TrackMask>::is_always_lock_free
              && std::atomic<StreamStatus>::is_always_lock_free, "The audio path requires lock-free atomics");

FrameIndex checkedOrigin(double start, double deviceRate)
{
    if (!(deviceRate >= 8000.0 && deviceRate <= 768000.0) || !(start >= 0.0 && start < tapeEnd))
        throw std::invalid_argument("Invalid audio device rate or tape position.");
    return static_cast<FrameIndex>(start);
}

Stereo interpolate(const Stereo& a, const Stereo& b, float fraction) noexcept
{
    return { a[0] + (b[0] - a[0]) * fraction, a[1] + (b[1] - a[1]) * fraction };
}

float approach(float current, float target, float rate) noexcept
{
    const auto difference = target - current;
    return std::abs(difference) < 0.00001f ? target : current + difference * rate;
}

float sampleAt(const float* samples, int index) noexcept
{
    if (samples == nullptr || !std::isfinite(samples[index]))
        return 0.0f;
    return std::clamp(samples[index], -16.0f, 16.0f);
}
Stereo stereoInput(const float* left, const float* right, int index) noexcept
{
    const auto l = sampleAt(left, index);
    return { l, right ? sampleAt(right, index) : l };
}

TapeFrame readInputs(const TrackInputs& inputs, TrackMask active, int index,
                     std::array<ChannelProcessor, trackCount>& channels, EffectsBus* effects) noexcept
{
    TapeFrame result {};
    for (std::size_t track = 0; track < trackCount; ++track)
        if ((active & (TrackMask{1} << track)) != 0)
        {
            const auto& route = inputs[track];
            const bool isReturn = effects && effects->isReturn(track);
            result[track] = isReturn ? channels[track].line(effects->output(track), false)
                                    : channels[track].line(stereoInput(route.left, route.right, index), route.right == nullptr);
        }
    return result;
}

void addChannel(Stereo sample, float gain, std::size_t track, Stereo& mixed, MeterPeaks& peaks,
                EffectsBus* effects, FxSends* send) noexcept
{
    for (std::size_t side = 0; side < 2; ++side)
    {
        sample[side] *= gain;
        mixed[side] += sample[side];
        peaks[track][side] = std::max(peaks[track][side], std::abs(sample[side]));
    }
    if (effects)
        effects->send(track, sample, *send);
}

void mixLive(const TapeFrame& input, const StreamLevels& levels, Stereo& mixed, MeterPeaks& peaks,
             EffectsBus* effects, FxSends& send) noexcept
{
    for (std::size_t track = 0; track < trackCount; ++track)
        if ((levels.monitor & (TrackMask{1} << track)) != 0)
            addChannel(input[track], levels.recordGain[track], track, mixed, peaks, effects, &send);
}

void writeMix(Stereo mixed, float gain, float* left, float* right, int index, MeterPeaks& peaks) noexcept
{
    for (std::size_t side = 0; side < 2; ++side)
    {
        mixed[side] *= gain;
        peaks[trackCount][side] = std::max(peaks[trackCount][side], std::abs(mixed[side]));
    }
    if (left)
        left[index] = std::clamp(right ? mixed[0] : (mixed[0] + mixed[1]) * 0.5f, -1.0f, 1.0f);
    if (right)
        right[index] = std::clamp(mixed[1], -1.0f, 1.0f);
}

using AtomicPeaks = std::array<std::array<std::atomic<float>, 2>, trackCount + 1>;

void publishPeaks(AtomicPeaks& target, const MeterPeaks& source) noexcept
{
    for (std::size_t meter = 0; meter < source.size(); ++meter)
        for (std::size_t side = 0; side < 2; ++side)
            target[meter][side].store(source[meter][side], std::memory_order_relaxed);
}

MeterPeaks readPeaks(const AtomicPeaks& source) noexcept
{
    MeterPeaks result {};
    for (std::size_t meter = 0; meter < result.size(); ++meter)
        for (std::size_t side = 0; side < 2; ++side)
            result[meter][side] = source[meter][side].load(std::memory_order_relaxed);
    return result;
}
}

LiveMonitor::LiveMonitor() noexcept
{
    setLevels({});
    publishPeaks(peaks, {});
}

void LiveMonitor::setLevels(const StreamLevels& levels) noexcept
{
    for (std::size_t i = 0; i < trackCount; ++i)
    {
        gains[i].store(levels.recordGain[i], std::memory_order_relaxed);
        channelTargets[i].store(levels.channels[i]);
    }
    master.store(levels.masterGain, std::memory_order_relaxed);
    mask.store(levels.monitor & ~levels.muted, std::memory_order_relaxed);
}

MeterPeaks LiveMonitor::meters() const noexcept { return readPeaks(peaks); }

void LiveMonitor::process(const float* left, const float* right, float* outLeft, float* outRight,
                          int count, double rate) noexcept
{
    TrackInputs inputs;
    inputs.fill({ left, right });
    process(inputs, outLeft, outRight, count, rate);
}

void LiveMonitor::process(const TrackInputs& inputs, float* outLeft, float* outRight,
                          int count, double rate, EffectsBus* effects) noexcept
{
    StreamLevels target;
    target.monitor = mask.load(std::memory_order_relaxed);
    target.masterGain = master.load(std::memory_order_relaxed);
    for (std::size_t i = 0; i < trackCount; ++i)
    {
        target.recordGain[i] = gains[i].load(std::memory_order_relaxed);
        lineChannels[i].configure(channelTargets[i].load(), rate);
    }
    current.monitor = target.monitor;
    const auto rateFactor = rate > 0.0 ? static_cast<float>(1.0 - std::exp(-100.0 / rate)) : 1.0f;
    MeterPeaks blockPeaks {};
    for (int i = 0; i < count; ++i)
    {
        for (std::size_t track = 0; track < trackCount; ++track)
            if ((current.monitor & (TrackMask{1} << track)) != 0)
                current.recordGain[track] = approach(current.recordGain[track], target.recordGain[track], rateFactor);
        current.masterGain = approach(current.masterGain, target.masterGain, rateFactor);
        Stereo mixed {};
        FxSends send {};
        mixLive(readInputs(inputs, current.monitor, i, lineChannels, effects), current, mixed, blockPeaks, effects, send);
        if (effects)
            effects->advance(send);
        writeMix(mixed, current.masterGain, outLeft, outRight, i, blockPeaks);
    }
    publishPeaks(peaks, blockPeaks);
}

class TapeStream::FrameQueue
{
public:
    static constexpr std::size_t capacity = 32768;

    // The writer owns tail. The reader owns head. acquire/release protects the
    // frame contents and reuse of slots without involving the disk thread in audio.
    std::size_t available() const noexcept
    {
        return static_cast<std::size_t>(tail.load(std::memory_order_acquire) - head.load(std::memory_order_relaxed));
    }

    std::size_t space() const noexcept
    {
        return capacity - static_cast<std::size_t>(tail.load(std::memory_order_relaxed)
                                                   - head.load(std::memory_order_acquire));
    }

    void push(const TapeFrame* source, std::size_t count) noexcept
    {
        const auto start = tail.load(std::memory_order_relaxed);
        for (std::size_t i = 0; i < count; ++i)
            frames[(start + i) % capacity] = source[i];
        tail.store(start + count, std::memory_order_release);
    }

    TapeFrame& at(std::size_t offset) noexcept
    {
        return frames[(head.load(std::memory_order_relaxed) + offset) % capacity];
    }

    void consume(std::size_t count) noexcept
    {
        head.store(head.load(std::memory_order_relaxed) + count, std::memory_order_release);
    }

private:
    std::array<TapeFrame, capacity> frames {};
    alignas(64) std::atomic<std::uint64_t> head { 0 };
    alignas(64) std::atomic<std::uint64_t> tail { 0 };
};

TapeStream::TapeStream(TrackStorage& disk, double start, TrackMask recording, double rate,
                       BounceRouting bounceRouting, TapeSettings tape, bool offline)
    : storage(disk), origin(checkedOrigin(start, rate)), recordingMask(recording), bounce(bounceRouting),
      offlineRender(offline), deviceRate(rate),
      nominalStep(projectRate / deviceRate), speedSmoothing(1.0 - std::exp(-1.0 / (0.020 * deviceRate))),
      smoothing(static_cast<float>(1.0 - std::exp(-1.0 / (0.010 * deviceRate)))),
      playback(std::make_unique<FrameQueue>()),
      capture(recording ? std::make_unique<FrameQueue>() : nullptr),
      readPosition(origin), phase(recording ? 0.0 : start - static_cast<double>(origin)),
      position(static_cast<double>(origin) + phase), tapeSaturation(tape.saturation, tape.saturationTone)
{
    if (recording > allTracks || (offlineRender && recording != 0))
        throw std::invalid_argument("Invalid recording track mask.");
    if ((bounce.sources & ~allTracks) != 0 || (bounce.sources & recordingMask) != 0
        || (bounce.destination & recordingMask) != bounce.destination
        || (bounce.destination & (bounce.destination - 1)) != 0
        || ((bounce.destination == 0) != (bounce.sources == 0)))
        throw std::invalid_argument("Invalid stereo bounce routing.");
    if (bounce.destination != 0 && !storage.hasAudioAtOrAfter(origin, bounce.sources))
        throw std::invalid_argument("The RMX sources have no recorded audio at or after this tape position.");

    setLevels({});
    setTapePlayback(tape);
    publishPeaks(peakLevels, {});

    // Synchronous preroll before the device can see this stream.
    for (int i = 0; i < 8; ++i)
        readAhead();
    if (recordingMask != 0)
        storage.beginTake(origin, recordingMask);

    if (offlineRender)
        return;

    try
    {
        worker = std::thread([this] { work(); });
    }
    catch (...)
    {
        if (recordingMask != 0)
            storage.finishTake(false);
        throw;
    }
}

TapeStream::~TapeStream()
{
    if (worker.joinable())
    {
        interrupt();
        finish();
    }
}

void TapeStream::setLevels(const StreamLevels& levels) noexcept
{
    for (std::size_t i = 0; i < trackCount; ++i)
    {
        playbackGain[i].store(levels.playbackGain[i], std::memory_order_relaxed);
        recordGain[i].store(levels.recordGain[i], std::memory_order_relaxed);
        channelTargets[i].store(levels.channels[i]);
    }
    masterGain.store(levels.masterGain, std::memory_order_relaxed);
    playbackMask.store(levels.playback, std::memory_order_relaxed);
    mutedMask.store(levels.muted, std::memory_order_relaxed);
    monitorMask.store(levels.monitor, std::memory_order_relaxed);
}

void TapeStream::setSpeedRatio(double ratio) noexcept
{
    if (std::isfinite(ratio))
        targetSpeed.store(std::clamp(ratio, minimumTapeSpeed, maximumTapeSpeed), std::memory_order_relaxed);
}

void TapeStream::setTapePlayback(const TapeSettings& settings) noexcept
{
    wow.store(settings.wow, std::memory_order_relaxed);
    flutter.store(settings.flutter, std::memory_order_relaxed);
    hiss.store(settings.hiss, std::memory_order_relaxed);
    rolloff.store(settings.rolloff, std::memory_order_relaxed);
    wowRate.store(settings.wowRate, std::memory_order_relaxed);
    flutterRate.store(settings.flutterRate, std::memory_order_relaxed);
    hissTone.store(settings.hissTone, std::memory_order_relaxed);
}

void TapeStream::advancePhase(double requestedSpeed) noexcept
{
    speed += (requestedSpeed - speed) * speedSmoothing;
    // Compensated summation keeps fractional phase from drifting in long takes.
    const auto increment = nominalStep * speed - phaseCorrection;
    const auto next = phase + increment;
    phaseCorrection = (next - phase) - increment;
    phase = next;
}

MeterPeaks TapeStream::meters() const noexcept
{
    return readPeaks(peakLevels);
}

void TapeStream::fail(StreamStatus failure) noexcept
{
    auto current = StreamStatus::running;
    result.compare_exchange_strong(current, failure);
}

void TapeStream::interrupt() noexcept
{
    fail(StreamStatus::deviceLost);
}

void TapeStream::readAhead()
{
    if (readPosition > tapeFrameCount || playback->space() < diskBlockFrames)
        return;

    // One zero frame beyond the physical end supports interpolation.
    const auto count = static_cast<std::size_t>(std::min<FrameIndex>(diskBlockFrames,
                                                                    tapeFrameCount + 1 - readPosition));
    storage.read(readPosition, diskBuffer.data(), count);
    playback->push(diskBuffer.data(), count);
    readPosition += static_cast<FrameIndex>(count);
}

void TapeStream::drainCapture()
{
    if (!capture)
        return;

    const auto count = std::min(capture->available(), diskBlockFrames);
    if (count == 0)
        return;

    for (std::size_t i = 0; i < count; ++i)
        diskBuffer[i] = capture->at(i);
    capture->consume(count);
    tapeSaturation.process(diskBuffer.data(), count, recordingMask);
    storage.append(diskBuffer.data(), count);
}

void TapeStream::work() noexcept
{
    try
    {
        while (!stopping.load())
        {
            const auto current = status();
            if (current != StreamStatus::running && current != StreamStatus::endOfTape)
                break;

            const bool writing = capture && capture->available() >= diskBlockFrames;
            const bool reading = playback->space() >= diskBlockFrames && readPosition <= tapeFrameCount
                                 && current == StreamStatus::running;
            if (writing)
                drainCapture();
            if (reading)
                readAhead();
            if (!reading && !writing)
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        if (capture && (status() == StreamStatus::running || status() == StreamStatus::endOfTape))
            while (capture->available() != 0)
                drainCapture();
    }
    catch (...)
    {
        result.store(StreamStatus::storageError);
    }
}

void TapeStream::finish()
{
    if (!worker.joinable())
        return;

    stopping.store(true);
    worker.join();
    if (capture)
    {
        try
        {
            const bool commit = status() == StreamStatus::running || status() == StreamStatus::endOfTape;
            storage.finishTake(commit);
            position.store(static_cast<double>(commit ? origin + capturedFrames : origin));
        }
        catch (...)
        {
            position.store(static_cast<double>(origin));
            result.store(StreamStatus::storageError);
        }
    }
}

bool TapeStream::playFrame(double offset, const StreamLevels& levels, Stereo& mixed, MeterPeaks& peaks,
                           EffectsBus* effects, FxSends* send) noexcept
{
    const auto first = static_cast<FrameIndex>(offset);
    const auto skip = static_cast<std::size_t>(first - playbackBase);
    const auto fraction = static_cast<float>(offset - static_cast<double>(first));
    const auto lastNeeded = first + static_cast<FrameIndex>(fraction > 0.0f);
    if (offlineRender && playback->available() <= static_cast<std::size_t>(lastNeeded - playbackBase))
    {
        try { readAhead(); }
        catch (...) { fail(StreamStatus::storageError); return false; }
    }
    if (playback->available() <= static_cast<std::size_t>(lastNeeded - playbackBase))
    {
        fail(StreamStatus::readUnderrun);
        return false;
    }

    // The consumer owns these queued frames until it retires them. Shape each
    // stereo pair once on the tape grid so playback and bounce share the EQ.
    for (; nextUnprocessedFrame <= lastNeeded; ++nextUnprocessedFrame)
    {
        auto& frame = playback->at(static_cast<std::size_t>(nextUnprocessedFrame - playbackBase));
        tapePlayback.process(frame);
        for (std::size_t track = 0; track < trackCount; ++track)
            frame[track] = tapeChannels[track].tape(frame[track]);
    }
    const auto& a = playback->at(skip);
    const auto& b = playback->at(skip + static_cast<std::size_t>(fraction > 0.0f));
    for (std::size_t track = 0; track < trackCount; ++track)
    {
        if ((levels.playback & (TrackMask{1} << track)) == 0)
            continue;

        const auto sample = interpolate(a[track], b[track], fraction);
        addChannel(sample, levels.playbackGain[track], track, mixed, peaks, effects, send);
    }
    return true;
}

bool TapeStream::captureFrame(const TapeFrame& input, const StreamLevels& levels, MeterPeaks& peaks) noexcept
{
    const auto remaining = tapeFrameCount - origin;
    while (capturedFrames < remaining && static_cast<double>(capturedFrames) <= phase + 1e-7)
    {
        if (capture->space() == 0)
        {
            fail(StreamStatus::writeOverrun);
            return false;
        }

        const auto fraction = hasPreviousInput
            ? (static_cast<double>(capturedFrames) - previousPhase) / (phase - previousPhase) : 1.0;
        const auto blend = static_cast<float>(std::clamp(fraction, 0.0, 1.0));
        Stereo remix {};
        if (bounce.destination != 0)
        {
            // A bounce copies the shared tape grid directly. Varispeed changes
            // monitoring and how fast we reach each frame, not its alignment.
            const auto& frame = playback->at(static_cast<std::size_t>(capturedFrames - playbackBase));
            for (std::size_t track = 0; track < trackCount; ++track)
                if ((bounce.sources & (TrackMask{1} << track)) != 0)
                    for (std::size_t side = 0; side < 2; ++side)
                        remix[side] += frame[track][side] * levels.playbackGain[track];
        }

        TapeFrame onTape {};
        for (std::size_t track = 0; track < trackCount; ++track)
        {
            if ((recordingMask & (TrackMask{1} << track)) == 0)
                continue;
            const auto sample = (bounce.destination & (TrackMask{1} << track)) != 0 ? remix
                : (hasPreviousInput ? interpolate(previousInput[track], input[track], blend) : input[track]);
            for (std::size_t side = 0; side < 2; ++side)
            {
                const auto value = sample[side] * levels.recordGain[track];
                onTape[track][side] = std::clamp(value, -maximumStoredSample, maximumStoredSample);
                peaks[track][side] = std::max(peaks[track][side], std::abs(value));
            }
        }
        capture->push(&onTape, 1);
        ++capturedFrames;
    }
    previousInput = input;
    previousPhase = phase;
    hasPreviousInput = true;
    return true;
}

void TapeStream::process(const float* left, const float* right, float* outputLeft, float* outputRight,
                         int sampleCount) noexcept
{
    TrackInputs inputs;
    inputs.fill({ left, right });
    process(inputs, outputLeft, outputRight, sampleCount);
}

void TapeStream::process(const TrackInputs& inputs, float* outputLeft, float* outputRight,
                         int sampleCount, EffectsBus* effects) noexcept
{
    StreamLevels levels;
    levels.playback = (playbackMask.load(std::memory_order_relaxed) | bounce.sources) & ~recordingMask;
    const auto muted = mutedMask.load(std::memory_order_relaxed);
    levels.playback &= ~muted;
    levels.monitor = monitorMask.load(std::memory_order_relaxed) & ~(bounce.destination | muted);
    for (std::size_t i = 0; i < trackCount; ++i)
    {
        levels.playbackGain[i] = playbackGain[i].load(std::memory_order_relaxed);
        levels.recordGain[i] = recordGain[i].load(std::memory_order_relaxed);
        const auto settings = channelTargets[i].load();
        lineChannels[i].configure(settings, deviceRate);
        tapeChannels[i].configure(settings, projectRate);
    }
    levels.masterGain = masterGain.load(std::memory_order_relaxed);
    MeterPeaks peaks {};
    if (!levelsInitialised)
    {
        currentLevels = levels;
        levelsInitialised = true;
    }
    currentLevels.playback = levels.playback;
    currentLevels.monitor = levels.monitor;

    TapeSettings tape;
    tape.wow = wow.load(std::memory_order_relaxed);
    tape.flutter = flutter.load(std::memory_order_relaxed);
    tape.hiss = hiss.load(std::memory_order_relaxed);
    tape.rolloff = rolloff.load(std::memory_order_relaxed);
    tape.wowRate = wowRate.load(std::memory_order_relaxed);
    tape.flutterRate = flutterRate.load(std::memory_order_relaxed);
    tape.hissTone = hissTone.load(std::memory_order_relaxed);
    tapePlayback.configure(tape);

    const auto inputMask = (recordingMask & ~bounce.destination) | levels.monitor;
    const auto held = paused.load();
    const auto requestedSpeed = targetSpeed.load(std::memory_order_relaxed);
    for (int i = 0; i < sampleCount; ++i)
    {
        for (std::size_t track = 0; track < trackCount; ++track)
        {
            currentLevels.playbackGain[track] = approach(currentLevels.playbackGain[track],
                                                          levels.playbackGain[track], smoothing);
            if (((recordingMask | levels.monitor) & (TrackMask{1} << track)) != 0)
                currentLevels.recordGain[track] = approach(currentLevels.recordGain[track],
                                                            levels.recordGain[track], smoothing);
        }
        currentLevels.masterGain = approach(currentLevels.masterGain, levels.masterGain, smoothing);
        const auto input = readInputs(inputs, inputMask, i, lineChannels, effects);
        Stereo mixed {};
        FxSends send {};
        if (!held && status() == StreamStatus::running)
        {
            if (!phaseStarted)
            {
                speed = requestedSpeed;
                phaseStarted = true;
            }
            if (phase >= static_cast<double>(tapeFrameCount - origin))
            {
                const auto end = tapeFrameCount - origin;
                if (capture && capturedFrames < end)
                {
                    // Verify the last source frame is queued before the final bounce write.
                    Stereo discardedMix {};
                    if (bounce.destination == 0
                        || playFrame(static_cast<double>(end - 1), currentLevels, discardedMix, peaks))
                        captureFrame(input, currentLevels, peaks);
                }
                fail(StreamStatus::endOfTape);
            }
            else if (playFrame(phase, currentLevels, mixed, peaks, effects, &send)
                     && (!capture || captureFrame(input, currentLevels, peaks)))
            {
                // Capture can still need frames preceding the current device sample.
                // Retire them only after both playback and capture have used them.
                const auto first = static_cast<FrameIndex>(phase);
                playback->consume(static_cast<std::size_t>(first - playbackBase));
                playbackBase = first;
                advancePhase(requestedSpeed);
            }
        }
        mixLive(input, currentLevels, mixed, peaks, effects, send);
        if (effects)
            effects->advance(send);
        writeMix(mixed, currentLevels.masterGain, outputLeft, outputRight, i, peaks);
    }
    position.store(std::min(tapeEnd, static_cast<double>(origin) + phase),
                   std::memory_order_relaxed);
    publishPeaks(peakLevels, peaks);
}
}
