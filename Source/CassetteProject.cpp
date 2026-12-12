#include "CassetteProject.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace tape
{
namespace
{
using namespace juce;
namespace fs = std::filesystem;

constexpr std::array tapeFields {
    &TapeSettings::saturation, &TapeSettings::wow, &TapeSettings::flutter, &TapeSettings::hiss,
    &TapeSettings::rolloff, &TapeSettings::wowRate, &TapeSettings::flutterRate,
    &TapeSettings::saturationTone, &TapeSettings::hissTone
};
constexpr std::array effectFields {
    &FxRackSettings::hallTime, &FxRackSettings::hallSize, &FxRackSettings::hallQuality,
    &FxRackSettings::delayTime, &FxRackSettings::delayQuality, &FxRackSettings::chorusWidth,
    &FxRackSettings::chorusDepth, &FxRackSettings::chorusDelay, &FxRackSettings::chorusFeedback
};
constexpr std::array<std::array<float, 2>, effectFields.size()> effectRanges {{
    { 0.1f, 5.0f }, { 0.1f, 10.0f }, { 0.0f, 1.0f }, { 60.0f, 250.0f }, { 0.0f, 1.0f },
    { 0.0f, 1.0f }, { 0.0f, 1.0f }, { 5.0f, 40.0f }, { 0.0f, 0.75f }
}};
constexpr std::array trackFields { &Track::trim, &Track::playbackLevel, &Track::recordLevel, &Track::pan };

String key(const char* prefix, std::size_t i) { return String(prefix) + String(static_cast<int>(i)); }
fs::path path(const File& file) { return fs::u8path(file.getFullPathName().toRawUTF8()); }

void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

float value(const XmlElement& node, const String& field, float fallback, float low, float high)
{
    const auto number = node.getDoubleAttribute(field, fallback);
    return std::isfinite(number) ? static_cast<float>(std::clamp(number, double(low), double(high))) : fallback;
}

class Staging
{
public:
    explicit Staging(const File& destination)
        : folder(destination.getSiblingFile(".tapedaw-stage-" + Uuid().toString()))
    {
        require(folder.createDirectory().wasOk(), "Could not create a staging directory.");
    }
    ~Staging() { folder.deleteRecursively(); }
    File folder;
};

std::unique_ptr<AudioFormatWriter> flac(const File& file)
{
    std::unique_ptr<OutputStream> stream = file.createOutputStream();
    require(stream != nullptr, "Could not open the FLAC output.");
    FlacAudioFormat format;
    auto writer = format.createWriterFor(stream, AudioFormatWriterOptions{}.withSampleRate(projectRate)
                                             .withNumChannels(2).withBitsPerSample(24));
    require(writer != nullptr, "Could not initialize the FLAC writer.");
    return writer;
}

void write(AudioFormatWriter& writer, float* left, float* right, int frames)
{
    const float* channels[] { left, right, nullptr };
    require(writer.writeFromFloatArrays(channels, 2, frames), "Could not write the FLAC output.");
}
}

XmlElement projectState(const Session& s)
{
    XmlElement root("TapeDAWProject");
    root.setAttribute("format", 1);
    root.setAttribute("position", s.transport.positionFrames());
    root.setAttribute("speed", s.transport.getVarispeed());
    root.setAttribute("master", s.masterLevel);
    root.setAttribute("masterMuted", s.masterMuted);
    auto* tape = root.createNewChildElement("Tape");
    for (std::size_t i = 0; i < tapeFields.size(); ++i)
        tape->setAttribute(key("p", i), s.tape.*tapeFields[i]);
    auto* fx = root.createNewChildElement("Effects");
    for (std::size_t i = 0; i < effectFields.size(); ++i)
        fx->setAttribute(key("p", i), s.fx.*effectFields[i]);
    fx->setAttribute("hallBypassed", s.fx.hallBypassed);
    fx->setAttribute("delayEnabled", s.fx.delayEnabled);
    fx->setAttribute("chorusBypassed", s.fx.chorusBypassed);
    for (std::size_t i = 0; i < s.fx.routing.sends.size(); ++i)
        fx->setAttribute(key("send", i), static_cast<int>(s.fx.routing.sends[i]));
    for (std::size_t i = 0; i < s.fx.routing.returns.size(); ++i)
        fx->setAttribute(key("return", i), s.fx.routing.returns[i]);
    for (std::size_t i = 0; i < s.tracks.size(); ++i)
    {
        const auto& track = s.tracks[i];
        auto* node = root.createNewChildElement("Track");
        node->setAttribute("index", static_cast<int>(i));
        node->setAttribute("mode", static_cast<int>(track.mode));
        node->setAttribute("muted", track.muted);
        for (std::size_t n = 0; n < trackFields.size(); ++n)
            node->setAttribute(key("p", n), track.*trackFields[n]);
        for (std::size_t n = 0; n < track.eqDb.size(); ++n)
            node->setAttribute(key("eq", n), track.eqDb[n]);
        for (std::size_t n = 0; n < track.sends.size(); ++n)
            node->setAttribute(key("send", n), track.sends[n]);
    }
    return root;
}

Session readProjectState(const XmlElement& root)
{
    require(root.hasTagName("TapeDAWProject") && root.getIntAttribute("format") == 1,
            "This is not a supported TapeDAW project.");
    Session s;
    s.transport.setPositionFromAudio(root.getDoubleAttribute("position"));
    s.transport.setVarispeed(value(root, "speed", 0.5f, 0.0f, 1.0f));
    s.masterLevel = value(root, "master", s.masterLevel, 0.0f, 1.0f);
    s.masterMuted = root.getBoolAttribute("masterMuted");
    if (const auto* tape = root.getChildByName("Tape"))
        for (std::size_t i = 0; i < tapeFields.size(); ++i)
        {
            auto& field = s.tape.*tapeFields[i];
            field = value(*tape, key("p", i), field, 0.0f, 1.0f);
        }
    if (const auto* fx = root.getChildByName("Effects"))
    {
        for (std::size_t i = 0; i < effectFields.size(); ++i)
        {
            auto& field = s.fx.*effectFields[i];
            field = value(*fx, key("p", i), field, effectRanges[i][0], effectRanges[i][1]);
        }
        s.fx.hallBypassed = fx->getBoolAttribute("hallBypassed", true);
        s.fx.delayEnabled = fx->getBoolAttribute("delayEnabled", false);
        s.fx.chorusBypassed = fx->getBoolAttribute("chorusBypassed", true);
        for (std::size_t i = 0; i < s.fx.routing.sends.size(); ++i)
            s.fx.routing.sends[i] = static_cast<FxProcessor>(jlimit(0, 3,
                fx->getIntAttribute(key("send", i), static_cast<int>(s.fx.routing.sends[i]))));
        for (std::size_t i = 0; i < s.fx.routing.returns.size(); ++i)
        {
            const int track = fx->getIntAttribute(key("return", i), -1);
            if (track >= 0 && track < static_cast<int>(trackCount) && !s.fx.routing.isReturn(static_cast<std::size_t>(track)))
                s.fx.routing.returns[i] = track;
        }
    }
    for (const auto* node : root.getChildWithTagNameIterator("Track"))
    {
        const auto index = node->getIntAttribute("index", -1);
        if (index < 0 || index >= static_cast<int>(trackCount))
            continue;
        auto& track = s.tracks[static_cast<std::size_t>(index)];
        track.muted = node->getBoolAttribute("muted");
        track.mode = static_cast<SourceMode>(jlimit(0, 2, node->getIntAttribute("mode")));
        for (std::size_t i = 0; i < trackFields.size(); ++i)
        {
            auto& field = track.*trackFields[i];
            field = value(*node, key("p", i), field, i == 3 ? -1.0f : 0.0f, 1.0f);
        }
        for (std::size_t i = 0; i < track.eqDb.size(); ++i)
            track.eqDb[i] = value(*node, key("eq", i), 0.0f, -12.0f, 12.0f);
        for (std::size_t i = 0; i < track.sends.size(); ++i)
            track.sends[i] = value(*node, key("send", i), 0.0f, 0.0f, 1.0f);
    }
    return s;
}

void saveCassetteProject(const File& destination, const TrackStorage& storage, const XmlElement& state)
{
    const auto target = path(destination);
    const bool replacing = fs::exists(target);
    require(!replacing || destination.getChildFile("Project.xml").existsAsFile(),
            "Choose a new folder or an existing TapeDAW project.");
    if (replacing)
    {
        const auto old = XmlDocument::parse(destination.getChildFile("Project.xml"));
        require(old != nullptr && old->hasTagName("TapeDAWProject"), "The existing folder is not a TapeDAW project.");
        for (const auto& entry : fs::directory_iterator(target))
            require(entry.path().filename() == "Audio" || entry.path().filename() == "Project.xml",
                    "The destination has extra files. Use Save Project As to protect them.");
    }
    const auto storagePath = fs::weakly_canonical(storage.directory());
    const auto savePath = fs::weakly_canonical(target);
    const auto overlap = std::mismatch(storagePath.begin(), storagePath.end(), savePath.begin(), savePath.end());
    require(overlap.first != storagePath.end() && overlap.second != savePath.end(),
            "Save the project outside its working cassette directory.");
    Staging stage(destination);
    storage.copyCommittedTo(path(stage.folder.getChildFile("Audio")));
    require(state.writeTo(stage.folder.getChildFile("Project.xml")), "Could not write the project settings.");

    const auto backup = path(stage.folder.getSiblingFile(".tapedaw-backup-" + Uuid().toString()));
    if (replacing)
        fs::rename(target, backup);
    try { fs::rename(path(stage.folder), target); }
    catch (...)
    {
        if (replacing)
        {
            std::error_code error;
            fs::rename(backup, target, error);
            if (error)
                throw std::runtime_error("Save failed. The previous version remains in " + backup.u8string());
        }
        throw;
    }
    if (replacing)
    {
        std::error_code error;
        fs::remove_all(backup, error);
    }
}

void exportCassette(const File& destination, const fs::path& cassette, const Session& s, bool stems,
                    const std::function<bool(double)>& progress)
{
    require(!destination.exists(), "Choose a new export name.");
    TrackStorage storage(cassette);
    const auto end = storage.recordedEnd();
    require(end > 0, "There is no recorded audio to export.");
    Staging stage(destination);
    std::array<float, diskBlockFrames> left {}, right {};
    if (stems)
    {
        std::array<std::unique_ptr<AudioFormatWriter>, trackCount> writers;
        for (std::size_t i = 0; i < writers.size(); ++i)
            writers[i] = flac(stage.folder.getChildFile("Track " + String(static_cast<int>(i + 1)) + ".flac"));
        std::array<TapeFrame, diskBlockFrames> block {};
        for (FrameIndex start = 0; start < end;)
        {
            if (!progress(static_cast<double>(start) / static_cast<double>(end)))
                return;
            const auto count = static_cast<int>(std::min<FrameIndex>(diskBlockFrames, end - start));
            storage.read(start, block.data(), static_cast<std::size_t>(count));
            for (std::size_t track = 0; track < writers.size(); ++track)
            {
                for (int i = 0; i < count; ++i)
                {
                    const auto& samples = block[static_cast<std::size_t>(i)][track];
                    left[static_cast<std::size_t>(i)] = std::clamp(samples[0], -1.0f, 1.0f);
                    right[static_cast<std::size_t>(i)] = std::clamp(samples[1], -1.0f, 1.0f);
                }
                write(*writers[track], left.data(), right.data(), count);
            }
            start += count;
        }
        for (auto& writer : writers)
            writer.reset();
        fs::rename(path(stage.folder), path(destination));
        return;
    }

    const auto stagedFile = stage.folder.getChildFile("Master.flac");
    auto writer = flac(stagedFile);
    auto playback = std::make_unique<TapeStream>(storage, 0.0, 0, projectRate, BounceRouting{}, s.tape, true);
    auto effects = std::make_unique<EffectsBus>();
    effects->prepare(projectRate);
    effects->publish(s.fx, s.tracks);
    effects->beginBlock();
    StreamLevels levels;
    const auto gain = [](float position) { const auto scaled = position / 0.85f; return scaled * scaled; };
    levels.masterGain = s.masterMuted ? 0.0f : gain(s.masterLevel);
    for (std::size_t i = 0; i < trackCount; ++i)
    {
        const auto& track = s.tracks[i];
        const auto bit = TrackMask{1} << i;
        if (track.mode != SourceMode::line)
            levels.playback |= bit;
        else if (s.fx.routing.isReturn(i))
            levels.monitor |= bit;
        if (track.muted)
            levels.muted |= bit;
        levels.channels[i] = { track.trim, track.pan, track.eqDb };
        levels.playbackGain[i] = gain(track.playbackLevel);
        levels.recordGain[i] = gain(track.armed ? track.recordLevel : track.playbackLevel);
    }
    require(levels.playback != 0, "Select TAP or RMX on the source tracks before exporting the master.");
    playback->setLevels(levels);
    const auto speed = s.transport.speedRatio();
    playback->setSpeedRatio(speed);
    const auto length = static_cast<FrameIndex>(std::ceil(static_cast<double>(end) / speed));
    for (FrameIndex at = 0; at < length;)
    {
        if (!progress(0.9 * static_cast<double>(at) / static_cast<double>(length)))
            return;
        const auto count = static_cast<int>(std::min<FrameIndex>(diskBlockFrames, length - at));
        playback->process(TrackInputs{}, left.data(), right.data(), count, effects.get());
        require(playback->status() == StreamStatus::running || playback->status() == StreamStatus::endOfTape,
                "Tape read failed during the master export.");
        write(*writer, left.data(), right.data(), count);
        at += count;
    }
    if (levels.monitor != 0)
    {
        playback->setPaused(true);
        AudioBuffer<float> tail(2, projectRate * 6);
        int lastAudible = 0;
        for (int at = 0; at < tail.getNumSamples();)
        {
            const int count = std::min(static_cast<int>(diskBlockFrames), tail.getNumSamples() - at);
            if (!progress(0.9 + 0.1 * at / tail.getNumSamples()))
                return;
            auto* l = tail.getWritePointer(0, at);
            auto* r = tail.getWritePointer(1, at);
            playback->process(TrackInputs{}, l, r, count, effects.get());
            for (int i = 0; i < count; ++i)
                if (std::max(std::abs(l[i]), std::abs(r[i])) > 0.0000316f)
                    lastAudible = at + i + 1;
            at += count;
        }
        if (lastAudible > 0)
            write(*writer, tail.getWritePointer(0), tail.getWritePointer(1), lastAudible);
    }
    writer.reset();
    require(!destination.exists(), "An export file with that name already exists.");
    fs::rename(path(stagedFile), path(destination));
}
}
