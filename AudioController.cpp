#include "AudioController.h"
#include "CassetteProject.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include <algorithm>
#include <cmath>

namespace tape
{
namespace
{
static_assert(std::atomic<TapeStream*>::is_always_lock_free && std::atomic<bool>::is_always_lock_free
              && std::atomic<unsigned>::is_always_lock_free, "The device callback requires lock-free atomics");

constexpr int automaticInput = -2;
constexpr int noInput = -1;
constexpr int channelItemOffset = 3;

float faderGain(float position)
{
    const auto scaled = position / 0.85f;
    return scaled * scaled;
}

juce::String describe(StreamStatus status)
{
    switch (status)
    {
        case StreamStatus::readUnderrun: return "The playback buffer ran out of data.";
        case StreamStatus::writeOverrun: return "The recording buffer filled before the disk could write it.";
        case StreamStatus::storageError: return "TapeDAW could not read, write, or finalize the cassette files.";
        case StreamStatus::deviceLost: return "The audio device stopped or changed.";
        case StreamStatus::running:
        case StreamStatus::endOfTape: return {};
    }
    return {};
}

class DeviceSettings final : public juce::Component, private juce::ChangeListener
{
public:
    using Routes = std::array<std::array<int, 2>, trackCount>;

    DeviceSettings(std::shared_ptr<juce::AudioDeviceManager> manager, Routes& assignments,
                   std::function<void()> onChange)
        : devices(std::move(manager)), routes(assignments), changed(std::move(onChange)),
          selector(*devices, 0, 256, 2, 2, false, false, false, false),
          tabs(juce::TabbedButtonBar::TabsAtTop)
    {
        addAndMakeVisible(tabs);
        tabs.addTab("Device", juce::Colour(0xff333738), &selector, false);
        tabs.addTab("Track Inputs", juce::Colour(0xff333738), &routing, false);
        routing.addAndMakeVisible(leftLabel);
        routing.addAndMakeVisible(rightLabel);
        routing.addAndMakeVisible(help);
        for (std::size_t track = 0; track < trackCount; ++track)
        {
            labels[track].setText("Track " + juce::String(static_cast<int>(track + 1)), juce::dontSendNotification);
            routing.addAndMakeVisible(labels[track]);
            for (std::size_t side = 0; side < 2; ++side)
            {
                auto& box = boxes[track][side];
                box.setTitle(labels[track].getText() + (side == 0 ? " left input" : " right input"));
                routing.addAndMakeVisible(box);
                box.onChange = [this, track, side]
                {
                    const int id = boxes[track][side].getSelectedId();
                    if (id != 0)
                    {
                        routes[track][side] = id - channelItemOffset;
                        changed();
                    }
                };
            }
        }
        devices->addChangeListener(this);
        refresh();
        setSize(600, 465);
    }

    ~DeviceSettings() override { devices->removeChangeListener(this); }

    void resized() override
    {
        tabs.setBounds(getLocalBounds().reduced(12));
        auto area = routing.getLocalBounds().reduced(12);
        help.setBounds(area.removeFromBottom(50));
        auto header = area.removeFromTop(26);
        header.removeFromLeft(75);
        leftLabel.setBounds(header.removeFromLeft(header.getWidth() / 2));
        rightLabel.setBounds(header);
        for (std::size_t track = 0; track < trackCount; ++track)
        {
            auto row = area.removeFromTop(32).reduced(0, 3);
            labels[track].setBounds(row.removeFromLeft(75));
            boxes[track][0].setBounds(row.removeFromLeft(row.getWidth() / 2).reduced(3, 0));
            boxes[track][1].setBounds(row.reduced(3, 0));
        }
    }

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    void refresh()
    {
        changed();
        auto* device = devices->getCurrentAudioDevice();
        const auto names = device ? device->getInputChannelNames() : juce::StringArray{};
        const auto active = device ? device->getActiveInputChannels() : juce::BigInteger{};
        for (std::size_t track = 0; track < trackCount; ++track)
            for (std::size_t side = 0; side < 2; ++side)
            {
                auto& box = boxes[track][side];
                box.clear(juce::dontSendNotification);
                box.addItem(side == 0 ? "Auto (first enabled)" : "Auto (default pair or mono)", 1);
                box.addItem(side == 0 ? "Disconnected" : "Mono (duplicate left)", 2);
                for (int channel = 0; channel < names.size(); ++channel)
                {
                    auto name = juce::String(channel + 1) + ". " + names[channel];
                    if (!active[channel])
                        name += " (disabled)";
                    box.addItem(name, channel + channelItemOffset);
                }
                const auto selected = routes[track][side];
                if (selected >= names.size())
                    box.addItem("Unavailable input " + juce::String(selected + 1), selected + channelItemOffset);
                box.setSelectedId(selected + channelItemOffset, juce::dontSendNotification);
            }
    }

    std::shared_ptr<juce::AudioDeviceManager> devices;
    Routes& routes;
    std::function<void()> changed;
    juce::AudioDeviceSelectorComponent selector;
    juce::Component routing;
    juce::TabbedComponent tabs;
    juce::Label leftLabel { {}, "Left input" };
    juce::Label rightLabel { {}, "Right input" };
    juce::Label help { {}, "Enable inputs on the Device tab. For mono, choose a left input and Mono on the right." };
    std::array<juce::Label, trackCount> labels;
    std::array<std::array<juce::ComboBox, 2>, trackCount> boxes;
};
}

AudioController::AudioController(Session& model) : session(model)
{
   #if JUCE_WINDOWS
    constexpr auto dataFolder = juce::File::windowsLocalAppData;
   #else
    constexpr auto dataFolder = juce::File::userApplicationDataDirectory;
   #endif
    appFolder = juce::File::getSpecialLocation(dataFolder).getChildFile("TapeDAW");
    preferences = appFolder.getChildFile("AudioPreferences.xml");
    auto saved = juce::XmlDocument::parse(preferences);
    if (saved && !saved->hasTagName("TapeDAWAudio"))
        saved.reset();
    routes.fill({ automaticInput, automaticInput });
    if (saved)
    {
        routeDevice = saved->getStringAttribute("routeDevice");
        const auto recovered = saved->getStringAttribute("workspace");
        if (recovered.length() == 32 && recovered.containsOnly("0123456789abcdef")
            && appFolder.getChildFile("Cassettes").getChildFile(recovered).isDirectory())
            workspaceId = recovered;
        for (auto* route : saved->getChildWithTagNameIterator("Track"))
        {
            const int track = route->getIntAttribute("index", -1);
            if (track >= 0 && track < static_cast<int>(trackCount))
                routes[static_cast<std::size_t>(track)] = {
                    juce::jlimit(automaticInput, 65533, route->getIntAttribute("left", automaticInput)),
                    juce::jlimit(automaticInput, 65533, route->getIntAttribute("right", automaticInput))
                };
        }
    }
    try
    {
        const auto path = workingFolder();
        storage = std::make_unique<TrackStorage>(
            std::filesystem::u8path(path.getFullPathName().toRawUTF8()));
        if (storage->hasInterruptedTake())
            startupMessage = "There is an unpublished take in the working cassette folder. "
                             "Playback uses the previously committed tracks.";
    }
    catch (const std::exception& error)
    {
        storage.reset();
        storageError = "Could not open the working cassette. " + juce::String(error.what());
        startupMessage = storageError;
    }

    deviceError = devices->initialise(2, 2, saved ? saved->getChildByName("DEVICESETUP") : nullptr, true);
    if (deviceError.isNotEmpty())
    {
        const auto outputError = devices->initialise(0, 2, nullptr, true);
        if (outputError.isNotEmpty())
            deviceError = outputError;
    }
    publishLevels();
    devices->addAudioCallback(this);
    publishInputs();
    savedSettings = cassetteSettings().toString();
}

AudioController::~AudioController()
{
    finishStream();
    devices->removeAudioCallback(this);
    if (auto* window = settings.getComponent())
    {
        window->clearContentComponent();
        window->exitModalState(0);
    }
    savePreferences();
}

void AudioController::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    effects.prepare(device->getCurrentSampleRate());
    instruments.prepare(device->getCurrentSampleRate());
    deviceRate.store(device->getCurrentSampleRate());
    deviceRevision.fetch_add(1);
}

void AudioController::audioDeviceStopped()
{
    deviceRate.store(0.0);
    deviceRevision.fetch_add(1);
    instruments.release();
}

void AudioController::audioDeviceError(const juce::String&)
{
    deviceRate.store(0.0);
    deviceRevision.fetch_add(1);
}

void AudioController::audioDeviceIOCallbackWithContext(const float* const* inputs, int numInputs,
                                                      float* const* outputs, int numOutputs, int frames,
                                                      const juce::AudioIODeviceCallbackContext&)
{
    float* outLeft = nullptr;
    float* outRight = nullptr;
    for (int i = 0; i < numOutputs; ++i)
    {
        if (!outputs[i])
            continue;
        if (!outLeft)
            outLeft = outputs[i];
        else if (!outRight)
            outRight = outputs[i];
        else
            std::fill_n(outputs[i], frames, 0.0f);
    }

    processing.store(true);
    auto* current = audioStream.load();
    effects.beginBlock();
    TrackInputs assigned {};
    TrackMask available = 0;
    if (routingRevision.load() == deviceRevision.load())
        for (std::size_t track = 0; track < trackCount; ++track)
        {
            const auto packed = callbackRoutes[track].load();
            const auto left = static_cast<int>(packed & 0xffffu) - 1;
            const auto right = static_cast<int>(packed >> 16) - 1;
            if (left < 0 || left >= numInputs || !inputs[left])
                continue;
            if (right >= 0 && (right >= numInputs || !inputs[right]))
                continue;
            assigned[track] = { inputs[left], right >= 0 ? inputs[right] : nullptr };
            available |= TrackMask{1} << track;
        }

    const auto pluginTracks = instruments.assignedMask();
    available &= ~pluginTracks;
    available |= effects.returnMask();

    if (current && (activeRevision.load() != deviceRevision.load() || !outLeft))
    {
        current->interrupt();
        current = nullptr;
    }
    for (int offset = 0; offset < frames;)
    {
        const auto count = pluginTracks != 0 ? std::min(InstrumentHost::blockSize, frames - offset) : frames;
        auto blockInputs = assigned;
        for (auto& input : blockInputs)
        {
            if (input.left)
                input.left += offset;
            if (input.right)
                input.right += offset;
        }
        const auto rendered = pluginTracks != 0 ? instruments.render(blockInputs, count) : TrackMask{0};
        if (current && (recordingInputs & ~(available | rendered)) != 0)
        {
            current->interrupt();
            current = nullptr;
        }

        auto* left = outLeft ? outLeft + offset : nullptr;
        auto* right = outRight ? outRight + offset : nullptr;
        if (current)
            current->process(blockInputs, left, right, count, &effects);
        else
            monitor.process(blockInputs, left, right, count, deviceRate.load(std::memory_order_relaxed), &effects);
        offset += count;
    }
    processing.store(false);
}

juce::String AudioController::inputDeviceKey() const
{
    const auto setup = devices->getAudioDeviceSetup();
    return setup.inputDeviceName.isEmpty() ? juce::String{}
        : devices->getCurrentAudioDeviceType() + "|" + setup.inputDeviceName;
}

void AudioController::publishInputs()
{
    const auto revision = deviceRevision.load();
    const auto key = inputDeviceKey();
    if (key.isNotEmpty() && key != routeDevice)
    {
        if (routeDevice.isNotEmpty())
            routes.fill({ noInput, noInput });
        routeDevice = key;
    }

    auto* device = devices->getCurrentAudioDevice();
    const auto active = device && key.isNotEmpty() ? device->getActiveInputChannels() : juce::BigInteger{};
    const int first = active.findNextSetBit(0);
    const int second = first < 0 ? -1 : active.findNextSetBit(first + 1);
    // WASAPI and ASIO pack enabled input buffers in physical channel order.
    // Zero denotes a missing input, so stored callback indices are one-based.
    const auto packedIndex = [&active](int physical)
    {
        if (physical < 0 || !active[physical])
            return 0u;
        unsigned index = 1;
        for (int channel = active.findNextSetBit(0); channel < physical;
             channel = active.findNextSetBit(channel + 1))
            ++index;
        return index;
    };

    for (std::size_t track = 0; track < trackCount; ++track)
    {
        const auto& route = routes[track];
        const int left = route[0] == automaticInput ? first : route[0];
        const int right = route[1] == automaticInput ? (left == first ? second : -1) : route[1];
        auto packed = packedIndex(left);
        if (right >= 0)
        {
            const auto index = packedIndex(right);
            packed = index == 0 ? 0 : packed | (index << 16);
        }
        callbackRoutes[track].store(packed);
    }
    routingRevision.store(revision);
}

TrackMask AudioController::missingInputs(TrackMask armed) const
{
    armed &= ~(session.fx.routing.returnMask() | instruments.readyMask());
    if (routingRevision.load() != deviceRevision.load())
        return armed;
    const auto assigned = instruments.assignedMask();
    for (std::size_t track = 0; track < trackCount; ++track)
        if ((assigned & (TrackMask{1} << track)) == 0 && (callbackRoutes[track].load() & 0xffffu) != 0)
            armed &= ~(TrackMask{1} << track);
    return armed;
}

void AudioController::savePreferences()
{
    juce::XmlElement saved("TapeDAWAudio");
    saved.setAttribute("routeDevice", routeDevice);
    saved.setAttribute("workspace", workspaceId);
    if (auto state = devices->createStateXml())
        saved.addChildElement(state.release());
    for (std::size_t track = 0; track < trackCount; ++track)
    {
        auto* route = saved.createNewChildElement("Track");
        route->setAttribute("index", static_cast<int>(track));
        route->setAttribute("left", routes[track][0]);
        route->setAttribute("right", routes[track][1]);
    }
    if (preferences.getParentDirectory().createDirectory().failed() || !saved.writeTo(preferences))
        startupMessage = "TapeDAW could not save Audio Preferences.";
}

void AudioController::publishLevels()
{
    StreamLevels levels;
    const auto returns = session.fx.routing.returnMask() | instruments.assignedMask();
    for (std::size_t track = 0; track < trackCount; ++track)
    {
        const auto& model = session.tracks[track];
        if (model.mode != SourceMode::line)
            levels.playback |= TrackMask{1} << track;
        else if (model.armed || (returns & (TrackMask{1} << track)) != 0)
            levels.monitor |= TrackMask{1} << track;
        levels.playbackGain[track] = faderGain(model.playbackLevel);
        levels.recordGain[track] = faderGain(model.armed ? model.recordLevel : model.playbackLevel);
        levels.channels[track] = { model.trim, model.pan, model.eqDb };
    }
    levels.masterGain = faderGain(session.masterLevel);
    monitor.setLevels(levels);
    effects.publish(session.fx, session.tracks);
    if (stream)
    {
        stream->setLevels(levels);
        stream->setTapePlayback(session.tape);
    }
}

void AudioController::setVarispeed(float normalized)
{
    session.transport.setVarispeed(normalized);
    if (stream)
        stream->setSpeedRatio(session.transport.speedRatio());
}

juce::String AudioController::startStream(const RecordRouting& routing)
{
    if (!storage)
        return storageError;
    const auto revision = deviceRevision.load();
    const auto rate = deviceRate.load();
    if (rate <= 0.0)
        return "Open Audio Preferences and select an output device. " + deviceError;
    if (missingInputs(routing.line) != 0)
        return "The input device changed. Check your input assignments before recording.";
    const auto position = session.transport.positionFrames();
    if (position >= tapeEnd)
        return "Rewind before starting at the end of the cassette.";

    try
    {
        stream = std::make_unique<TapeStream>(*storage, position, routing.destinations(), rate, routing.bounce, session.tape);
        stream->setPaused(session.transport.motion() == Motion::paused);
        stream->setSpeedRatio(session.transport.speedRatio());
        publishLevels();
        activeRevision.store(revision);
        recordingInputs = routing.line;
        audioStream.store(stream.get());
        return {};
    }
    catch (const std::exception& error)
    {
        return "Unable to start the tape stream. " + juce::String(error.what());
    }
}

juce::String AudioController::finishStream()
{
    if (!stream)
        return {};

    // Sequential consistency orders the pointer exchange against the callback's
    // processing flag. Later callbacks can only observe the null pointer.
    audioStream.store(nullptr);
    while (processing.load())
        std::this_thread::yield();

    if (activeRevision.load() != deviceRevision.load())
        stream->interrupt();
    const bool wasRecording = stream->isRecording();
    stream->finish();
    session.transport.setPositionFromAudio(stream->positionFrames());
    auto message = describe(stream->status());
    stream.reset();
    if (wasRecording && message.isNotEmpty())
        message += " The take was not published. Previously committed audio is intact.";
    return message;
}

juce::String AudioController::command(Command action)
{
    auto& transport = session.transport;
    const auto motion = transport.motion();
    RecordRouting routing;
    if (settings != nullptr && (action == Command::play || action == Command::record || action == Command::pause))
        return "Close Audio Preferences before moving tape.";

    if (action == Command::record)
    {
        if (transport.recordSelected())
            return {};
        routing = recordRouting(session.tracks);
        if (routing.error)
            return routing.error;
        if (storage && routing.bounce.destination != 0
            && !storage->hasAudioAtOrAfter(static_cast<FrameIndex>(transport.positionFrames()), routing.bounce.sources))
            return "The RMX sources have no recorded audio at or after this tape position. Rewind to the source audio.";
        publishInputs();
        if (const auto missing = missingInputs(routing.line))
        {
            juce::StringArray tracks;
            for (std::size_t track = 0; track < trackCount; ++track)
                if ((missing & (TrackMask{1} << track)) != 0)
                    tracks.add(juce::String(static_cast<int>(track + 1)));
            return "Assign enabled inputs in Audio Preferences for armed tracks " + tracks.joinIntoString(", ") + ".";
        }
    }

    if (action == Command::pause)
    {
        transport.command(action);
        if (stream)
            stream->setPaused(transport.motion() == Motion::paused);
        return {};
    }

    if (action == Command::play && motion == Motion::playing)
        return {};

    if (stream)
    {
        auto error = finishStream();
        if (error.isNotEmpty())
        {
            transport.command(Command::stop);
            return error;
        }
    }

    if (!transport.command(action, routing.destinations() != 0))
        return "Rewind before recording at the end of the cassette.";

    if (transport.motion() != Motion::playing && !transport.recordSelected())
        return {};

    auto error = startStream(routing);
    if (error.isNotEmpty())
        transport.command(Command::stop);
    return error;
}

void AudioController::decayMeters(const MeterPeaks& peaks, double elapsedSeconds)
{
    const auto decay = static_cast<float>(std::exp(-elapsedSeconds * 7.0));
    for (std::size_t meter = 0; meter < peaks.size(); ++meter)
        for (std::size_t side = 0; side < 2; ++side)
            session.meterPeaks[meter][side] = std::max(peaks[meter][side], session.meterPeaks[meter][side] * decay);
}

juce::String AudioController::update(double elapsedSeconds)
{
    auto message = std::move(startupMessage);
    startupMessage.clear();
    if (routingRevision.load() != deviceRevision.load())
        publishInputs();
    publishLevels();
    MeterPeaks peaks = deviceRate.load() > 0.0 ? monitor.meters() : MeterPeaks{};
    if (stream)
    {
        if (activeRevision.load() != deviceRevision.load())
            stream->interrupt();
        if (stream->status() == StreamStatus::running)
        {
            session.transport.setPositionFromAudio(stream->positionFrames());
            peaks = stream->meters();
        }
        else
        {
            const auto error = finishStream();
            session.transport.command(Command::stop);
            if (error.isNotEmpty())
                message = error;
        }
    }
    else if (session.transport.motion() == Motion::rewinding || session.transport.motion() == Motion::forwarding)
    {
        session.transport.advance(elapsedSeconds);
    }
    decayMeters(peaks, elapsedSeconds);
    return message;
}

bool AudioController::canManageCassette() const noexcept
{
    return session.transport.motion() == Motion::stopped && !stream && settings == nullptr;
}

juce::File AudioController::workingFolder() const
{
    return workspaceId.isEmpty() ? appFolder.getChildFile("WorkingCassette")
                                 : appFolder.getChildFile("Cassettes").getChildFile(workspaceId);
}

juce::XmlElement AudioController::cassetteSettings() const
{
    auto state = projectState(session);
    auto* input = state.createNewChildElement("Inputs");
    input->setAttribute("device", routeDevice);
    for (std::size_t track = 0; track < routes.size(); ++track)
    {
        auto* node = input->createNewChildElement("Input");
        node->setAttribute("track", static_cast<int>(track));
        node->setAttribute("left", routes[track][0]);
        node->setAttribute("right", routes[track][1]);
    }
    return state;
}

bool AudioController::hasProjectChanges() const
{
    return (storage && storage->recordedEnd() != 0 && storage->revision() != savedGeneration)
        || cassetteSettings().toString() != savedSettings || instruments.assignedMask() != 0;
}

juce::String AudioController::newProject() { return replaceCassette({}, false); }
juce::String AudioController::openProject(const juce::File& manifest, bool load)
{
    return replaceCassette(manifest, load);
}

juce::String AudioController::replaceCassette(const juce::File& manifest, bool load)
{
    if (!canManageCassette())
        return "Stop the tape before changing cassettes.";
    const auto nextId = juce::Uuid().toString();
    const auto parent = appFolder.getChildFile("Cassettes");
    const auto target = parent.getChildFile(nextId);
    bool committed = false;
    try
    {
        if (parent.createDirectory().failed())
            throw std::runtime_error("Could not create a new working cassette.");
        Session loaded;
        std::unique_ptr<juce::XmlElement> state;
        if (manifest != juce::File{})
        {
            state = juce::XmlDocument::parse(manifest);
            if (!state)
                throw std::runtime_error("Could not read Project.xml.");
            loaded = readProjectState(*state);
            const auto source = manifest.getSiblingFile("Audio");
            if (!source.isDirectory())
                throw std::runtime_error("The project's Audio folder is missing.");
            TrackStorage original(std::filesystem::u8path(source.getFullPathName().toRawUTF8()));
            original.copyCommittedTo(std::filesystem::u8path(target.getFullPathName().toRawUTF8()));
        }
        auto next = std::make_unique<TrackStorage>(std::filesystem::u8path(target.getFullPathName().toRawUTF8()));
        devices->removeAudioCallback(this);
        juce::String warnings;
        try
        {
            warnings = instruments.restoreProject(state ? state->getChildByName("Instruments") : nullptr, load, loaded);
        }
        catch (...)
        {
            warnings = "One or more instruments could not be restored.";
        }
        session = loaded;
        storage = std::move(next);
        workspaceId = nextId;
        project = state ? manifest.getParentDirectory() : juce::File{};
        storageError.clear();
        committed = true;
        if (state)
            if (const auto* input = state->getChildByName("Inputs"))
            {
                if (input->getStringAttribute("device") == inputDeviceKey())
                {
                    routeDevice = inputDeviceKey();
                    for (const auto* node : input->getChildWithTagNameIterator("Input"))
                    {
                        const auto index = node->getIntAttribute("track", -1);
                        if (index >= 0 && index < static_cast<int>(trackCount))
                            routes[static_cast<std::size_t>(index)] = {
                                juce::jlimit(automaticInput, 65533, node->getIntAttribute("left", automaticInput)),
                                juce::jlimit(automaticInput, 65533, node->getIntAttribute("right", automaticInput))
                            };
                    }
                }
                else
                {
                    routes.fill({ noInput, noInput });
                    routeDevice = inputDeviceKey();
                    if (warnings.isNotEmpty())
                        warnings += " ";
                    warnings += "Physical inputs were disconnected because the saved audio device differs.";
                }
            }
        publishLevels();
        devices->addAudioCallback(this);
        publishInputs();
        savePreferences();
        savedGeneration = storage->revision();
        savedSettings = cassetteSettings().toString();
        return warnings;
    }
    catch (const std::exception& error)
    {
        if (!committed)
            target.deleteRecursively();
        return "Could not change cassettes. " + juce::String(error.what());
    }
}

juce::String AudioController::saveProject(const juce::File& destination)
{
    if (!canManageCassette() || !storage)
        return "Stop the tape and open a working cassette before saving.";
    if (destination != project && destination.exists())
        return "Choose a new name for Save Project As.";
    try
    {
        auto state = cassetteSettings();
        const auto settingsXml = state.toString();
        if (instruments.assignedMask() != 0)
        {
            devices->removeAudioCallback(this);
            try { instruments.writeProject(state); }
            catch (...)
            {
                devices->addAudioCallback(this);
                publishInputs();
                throw;
            }
            devices->addAudioCallback(this);
            publishInputs();
        }
        else
        {
            instruments.writeProject(state);
        }
        saveCassetteProject(destination, *storage, state);
        project = destination;
        savedSettings = settingsXml;
        savedGeneration = storage->revision();
        return {};
    }
    catch (const std::exception& error)
    {
        return "Could not save the project. " + juce::String(error.what());
    }
    catch (...)
    {
        return "An instrument could not provide its saved state.";
    }
}

void AudioController::openInstruments(juce::Component& owner)
{
    instruments.show(owner, session.transport, [this](const std::function<void()>& edit)
    {
        if (session.transport.motion() != Motion::stopped || stream)
            return false;
        devices->removeAudioCallback(this);
        try
        {
            edit();
        }
        catch (...)
        {
            devices->addAudioCallback(this);
            publishInputs();
            throw;
        }
        devices->addAudioCallback(this);
        publishInputs();
        publishLevels();
        return true;
    });
}

juce::String AudioController::openSettings(juce::Component& owner)
{
    if (auto* window = settings.getComponent())
    {
        window->toFront(true);
        return {};
    }

    const auto error = finishStream();
    session.transport.command(Command::stop);
    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "TapeDAW Audio Preferences";
    options.dialogBackgroundColour = juce::Colour(0xff333738);
    options.content.setOwned(new DeviceSettings(devices, routes, [this]
    {
        publishInputs();
        savePreferences();
    }));
    options.componentToCentreAround = &owner;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;
    settings = options.launchAsync();
    return error;
}
}
