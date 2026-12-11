#include "InstrumentHost.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <limits>

namespace tape
{
namespace
{
using namespace juce;

File vst3Bundle(const String& identifier)
{
    if (!File::isAbsolutePath(identifier))
        return {};
    const File file(identifier);
    if (!file.exists())
        return {};
    for (auto parent = file; parent != parent.getParentDirectory(); parent = parent.getParentDirectory())
        if (parent.hasFileExtension("vst3"))
            return parent;
    return {};
}

bool decodeProjectState(const String& encoded, MemoryBlock& state)
{
    const auto separator = encoded.indexOfChar('.');
    if (separator < 1)
        return false;
    const auto bytes = encoded.substring(0, separator).getLargeIntValue();
    const auto available = encoded.length() - separator - 1;
    return bytes >= 0 && bytes <= static_cast<int64>(available) * 6 / 8
           && bytes <= std::numeric_limits<int>::max() && state.fromBase64Encoding(encoded);
}

class HostWindow final : public DocumentWindow
{
public:
    explicit HostWindow(const String& title)
        : DocumentWindow(title, Colour(0xff343839), closeButton)
    {
        setUsingNativeTitleBar(true);
    }

    void closeButtonPressed() override
    {
        setVisible(false);
        if (onClose)
            onClose();
    }

    std::function<void()> onClose;
};

class InstrumentPanel final : public Component, private MidiKeyboardStateListener
{
public:
    InstrumentPanel(InstrumentHost& host, const Transport& transport, InstrumentHost::Edit edit)
        : instruments(host), tapeTransport(transport), editInstrument(std::move(edit))
    {
        for (int i = 0; i < static_cast<int>(trackCount); ++i)
            tracks.addItem("Track " + String(i + 1), i + 1);
        tracks.setSelectedId(1);
        tracks.onChange = [this]
        {
            keys.reset();
            instruments.panic(track);
            track = static_cast<std::size_t>(jmax(0, tracks.getSelectedId() - 1));
            refresh();
        };
        choose.onClick = [this] { browse(); };
        load.onClick = [this]
        {
            const auto index = types.getSelectedItemIndex();
            if (isPositiveAndBelow(index, descriptions.size()))
                change(&descriptions.getReference(index));
        };
        remove.onClick = [this] { change(nullptr); };
        editor.onClick = [this]
        {
            try { instruments.showEditor(track); }
            catch (...) { status.setText("The plugin could not open its editor.", dontSendNotification); }
        };
        stopNotes.onClick = [this] { keys.reset(); instruments.panic(track); };
        for (auto* component : std::array<Component*, 10>{ &tracks, &source, &choose, &types,
                &load, &remove, &editor, &stopNotes, &keyboard, &status })
            addAndMakeVisible(*component);
        keys.addListener(this);
        setSize(660, 300);
        refresh();
    }

    ~InstrumentPanel() override
    {
        keys.removeListener(this);
        instruments.panic(track);
    }

    void visibilityChanged() override
    {
        if (!isShowing())
        {
            keys.reset();
            instruments.panic(track);
        }
    }

    void paint(Graphics& graphics) override { graphics.fillAll(Colour(0xff343839)); }

    void resized() override
    {
        auto area = getLocalBounds().reduced(14);
        auto row = area.removeFromTop(34);
        tracks.setBounds(row.removeFromLeft(120).reduced(3));
        source.setBounds(row.reduced(3));
        row = area.removeFromTop(34);
        choose.setBounds(row.removeFromLeft(138).reduced(3));
        load.setBounds(row.removeFromRight(90).reduced(3));
        types.setBounds(row.reduced(3));
        row = area.removeFromTop(34);
        editor.setBounds(row.removeFromLeft(110).reduced(3));
        remove.setBounds(row.removeFromLeft(110).reduced(3));
        stopNotes.setBounds(row.removeFromLeft(110).reduced(3));
        status.setBounds(area.removeFromTop(42));
        keyboard.setBounds(area.reduced(3));
    }

private:
    void refresh()
    {
        const auto name = instruments.name(track);
        source.setText(name.isEmpty() ? "Physical LINE input or assigned FX return" : name, dontSendNotification);
        const bool loaded = name.isNotEmpty();
        editor.setEnabled(loaded);
        remove.setEnabled(loaded);
    }

    void change(const PluginDescription* description)
    {
        if (tapeTransport.motion() != Motion::stopped)
        {
            status.setText("Stop the transport before changing instruments.", dontSendNotification);
            return;
        }
        keys.reset();
        instruments.panic(track);
        const auto message = instruments.install(track, description, editInstrument);
        status.setText(message.isEmpty() ? "Use the keyboard below or open the instrument editor." : message,
                       dontSendNotification);
        refresh();
    }

    void browse()
    {
        chooser = std::make_unique<FileChooser>("Choose a VST3 instrument", folder, "*.vst3", false);
        const SafePointer<InstrumentPanel> safe(this);
        chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles
                                | FileBrowserComponent::canSelectDirectories,
            [safe](const FileChooser& choice)
            {
                if (safe == nullptr || choice.getResult() == File{})
                    return;
                if (safe->tapeTransport.motion() != Motion::stopped)
                {
                    safe->status.setText("Stop the transport before inspecting a plugin.", dontSendNotification);
                    return;
                }
                const auto file = choice.getResult();
                safe->folder = file.getParentDirectory();
                safe->descriptions = safe->instruments.inspect(file);
                safe->types.clear(dontSendNotification);
                int id = 1;
                for (const auto& description : safe->descriptions)
                    safe->types.addItem(description.name, id++);
                if (!safe->descriptions.isEmpty())
                    safe->types.setSelectedId(1, dontSendNotification);
                safe->status.setText(safe->descriptions.isEmpty()
                    ? "No compatible VST3 instruments were found in that bundle."
                    : "Select an instrument and click Load.", dontSendNotification);
            });
    }

    void handleNoteOn(MidiKeyboardState*, int, int key, float velocity) override
    {
        instruments.note(track, key, velocity);
    }

    void handleNoteOff(MidiKeyboardState*, int, int key, float) override
    {
        instruments.note(track, key, 0.0f);
    }

    InstrumentHost& instruments;
    const Transport& tapeTransport;
    InstrumentHost::Edit editInstrument;
    std::size_t track = 0;
    MidiKeyboardState keys;
    MidiKeyboardComponent keyboard { keys, MidiKeyboardComponent::horizontalKeyboard };
    ComboBox tracks, types;
    Label source, status;
    TextButton choose { "Choose .vst3" }, load { "Load" }, remove { "Unload" },
               editor { "Open editor" }, stopNotes { "All notes off" };
    File folder =
       #if JUCE_WINDOWS
        File::getSpecialLocation(File::globalApplicationsDirectory).getChildFile("Common Files").getChildFile("VST3");
       #else
        File::getSpecialLocation(File::userHomeDirectory).getChildFile(".vst3");
       #endif
    Array<PluginDescription> descriptions;
    std::unique_ptr<FileChooser> chooser;
};
}

InstrumentHost::Slot::Slot() { midi.ensureSize(8192); }

InstrumentHost::InstrumentHost()
{
    formats.addFormat(std::make_unique<juce::VST3PluginFormat>());
}

InstrumentHost::~InstrumentHost()
{
    window.reset();
    for (auto& slot : slots)
    {
        slot.editor.reset();
        slot.plugin.reset();
    }
}

void InstrumentHost::show(juce::Component& owner, const Transport& transport, Edit edit)
{
    if (!window)
    {
        auto dialog = std::make_unique<HostWindow>("TapeDAW VST3 Inputs");
        dialog->onClose = [this]
        {
            for (std::size_t track = 0; track < slots.size(); ++track)
                panic(track);
        };
        dialog->setContentOwned(new InstrumentPanel(*this, transport, std::move(edit)), true);
        window = std::move(dialog);
        window->centreAroundComponent(&owner, window->getWidth(), window->getHeight());
    }
    window->setVisible(true);
    window->toFront(true);
}

void InstrumentHost::prepare(double newRate) noexcept
{
    if (rate.load() > 0.0)
        release();
    rate.store(newRate);
    for (auto& slot : slots)
    {
        slot.prepared = false;
        if (!slot.plugin)
            continue;
        try
        {
            slot.plugin->setRateAndBufferSizeDetails(newRate, blockSize);
            slot.plugin->prepareToPlay(newRate, blockSize);
            slot.prepared = true;
            slot.fault.store(false);
        }
        catch (...)
        {
            slot.fault.store(true);
        }
    }
}

void InstrumentHost::release() noexcept
{
    rate.store(0.0);
    for (auto& slot : slots)
    {
        if (slot.prepared)
        {
            try { slot.plugin->releaseResources(); }
            catch (...) { slot.fault.store(true); }
        }
        slot.prepared = false;
        slot.flush.store(true);
    }
}

TrackMask InstrumentHost::assignedMask() const noexcept
{
    TrackMask mask = 0;
    for (std::size_t i = 0; i < slots.size(); ++i)
        if (slots[i].published.load())
            mask |= TrackMask{1} << i;
    return mask;
}

TrackMask InstrumentHost::readyMask() const noexcept
{
    if (rate.load() <= 0.0)
        return 0;
    TrackMask mask = 0;
    for (std::size_t i = 0; i < slots.size(); ++i)
        if (slots[i].published.load() && !slots[i].fault.load())
            mask |= TrackMask{1} << i;
    return mask;
}

TrackMask InstrumentHost::render(TrackInputs& inputs, int frames) noexcept
{
    TrackMask mask = 0;
    for (std::size_t i = 0; i < slots.size(); ++i)
    {
        auto& slot = slots[i];
        if (!slot.plugin)
            continue;
        inputs[i] = {};
        if (!slot.prepared || slot.fault.load())
            continue;
        slot.midi.clear();
        const bool flush = slot.flush.exchange(false);
        const auto ready = slot.queue.getNumReady();
        {
            const auto reading = slot.queue.read(ready);
            reading.forEach([&slot, flush](int index)
            {
                if (flush)
                    return;
                const auto event = slot.notes[static_cast<std::size_t>(index)];
                const auto message = event.velocity > 0.0f ? juce::MidiMessage::noteOn(1, event.key, event.velocity)
                                                           : juce::MidiMessage::noteOff(1, event.key);
                slot.midi.addEvent(message, 0);
            });
        }
        if (flush)
        {
            for (int key = 0; key < 128; ++key)
                slot.midi.addEvent(juce::MidiMessage::noteOff(1, key), 0);
            slot.midi.addEvent(juce::MidiMessage::allNotesOff(1), 0);
        }
        auto channels = slot.audio.getArrayOfWritePointers();
        const int outputs = slot.plugin->getTotalNumOutputChannels();
        if (outputs < 1 || outputs > 2 || slot.plugin->getTotalNumInputChannels() != 0)
        {
            slot.fault.store(true);
            continue;
        }
        juce::AudioBuffer<float> block(channels, outputs, frames);
        block.clear();
        try
        {
            slot.plugin->processBlock(block, slot.midi);
        }
        catch (...)
        {
            slot.fault.store(true);
            continue;
        }
        inputs[i] = { channels[0], outputs == 2 ? channels[1] : nullptr };
        mask |= TrackMask{1} << i;
    }
    return mask;
}

juce::String InstrumentHost::name(std::size_t track) const
{
    const auto& slot = slots[track];
    if (!slot.plugin)
        return {};
    return slot.plugin->getName() + (slot.fault.load() ? " (audio unavailable)" : "");
}

juce::Array<juce::PluginDescription> InstrumentHost::inspect(const juce::File& file)
{
    juce::Array<juce::PluginDescription> instruments;
    if (!file.hasFileExtension("vst3"))
        return instruments;
    try
    {
        juce::OwnedArray<juce::PluginDescription> found;
        formats.getFormat(0)->findAllTypesForFile(found, file.getFullPathName());
        for (const auto* type : found)
            if (type->isInstrument)
                instruments.add(*type);
    }
    catch (...) {}
    return instruments;
}

juce::String InstrumentHost::install(std::size_t track, const juce::PluginDescription* type, const Edit& edit,
                                     const juce::MemoryBlock* state)
{
    std::unique_ptr<juce::AudioPluginInstance> replacement;
    try
    {
        if (type)
        {
            juce::String error;
            const auto deviceRate = rate.load();
            replacement = formats.createPluginInstance(*type, deviceRate > 0.0 ? deviceRate : 48000.0,
                                                       blockSize, error);
            if (!replacement)
                return "Could not load the VST3. " + error;

            replacement->disableNonMainBuses();
            auto layout = replacement->getBusesLayout();
            if (!layout.inputBuses.isEmpty())
                layout.inputBuses.set(0, juce::AudioChannelSet::disabled());
            if (layout.outputBuses.isEmpty())
                return "The plugin has no audio output.";
            layout.outputBuses.set(0, juce::AudioChannelSet::stereo());
            if (!replacement->setBusesLayout(layout))
            {
                layout.outputBuses.set(0, juce::AudioChannelSet::mono());
                if (!replacement->setBusesLayout(layout))
                    return "The plugin needs audio inputs or an unsupported output layout.";
            }
            const auto outputs = replacement->getTotalNumOutputChannels();
            if (replacement->getTotalNumInputChannels() != 0 || outputs < 1 || outputs > 2)
                return "Choose a mono or stereo instrument with no audio input.";
            if (state && state->getSize() > 0)
                replacement->setStateInformation(state->getData(), static_cast<int>(state->getSize()));
        }
        if (!edit([&]
        {
            auto& slot = slots[track];
            slot.editor.reset();
            slot.pendingProject.reset();
            slot.description = type ? std::optional<juce::PluginDescription>(*type) : std::nullopt;
            slot.plugin = std::move(replacement);
            slot.queue.reset();
            slot.flush.store(false);
            slot.fault.store(false);
            slot.published.store(slot.plugin != nullptr);
        }))
            return "Stop the transport before changing instruments.";
        return slots[track].fault.load() ? "The instrument could not start audio." : juce::String{};
    }
    catch (...)
    {
        return "The VST3 reported an error during setup.";
    }
}

void InstrumentHost::writeProject(juce::XmlElement& root) const
{
    auto* plugins = root.createNewChildElement("Instruments");
    for (std::size_t track = 0; track < slots.size(); ++track)
    {
        const auto& slot = slots[track];
        if (slot.pendingProject && !slot.plugin)
            plugins->addChildElement(new juce::XmlElement(*slot.pendingProject));
        if (!slot.plugin)
            continue;
        auto* node = plugins->createNewChildElement("Instrument");
        node->setAttribute("track", static_cast<int>(track));
        if (slot.description)
            node->addChildElement(slot.description->createXml().release());
        juce::MemoryBlock state;
        slot.plugin->getStateInformation(state);
        node->setAttribute("state", state.toBase64Encoding());
    }
}

juce::String InstrumentHost::restoreProject(const juce::XmlElement* plugins, bool load, Session& session)
{
    window.reset();
    const Edit immediate = [](const std::function<void()>& change) { change(); return true; };
    for (std::size_t track = 0; track < slots.size(); ++track)
        install(track, nullptr, immediate);
    juce::StringArray missing;
    if (!plugins)
        return {};
    for (const auto* node : plugins->getChildWithTagNameIterator("Instrument"))
    {
        const auto track = node->getIntAttribute("track", -1);
        if (track < 0 || track >= static_cast<int>(trackCount))
            continue;
        const auto index = static_cast<std::size_t>(track);
        const auto* xml = node->getChildByName("PLUGIN");
        juce::PluginDescription type;
        juce::MemoryBlock state;
        try
        {
            if (load && xml && type.loadFromXml(*xml) && type.pluginFormatName == "VST3"
                && decodeProjectState(node->getStringAttribute("state"), state))
            {
                const auto bundle = vst3Bundle(type.fileOrIdentifier);
                if (bundle != juce::File{})
                {
                    type.fileOrIdentifier = bundle.getFullPathName();
                    if (install(index, &type, immediate, &state).isEmpty())
                        continue;
                }
            }
        }
        catch (...) {}
        slots[index].pendingProject = std::make_unique<juce::XmlElement>(*node);
        if (session.tracks[index].mode == SourceMode::line)
            session.tracks[index].mode = SourceMode::tape;
        missing.add("Track " + juce::String(track + 1));
    }
    return missing.isEmpty() ? juce::String{} :
        "Instruments were skipped or unavailable on " + missing.joinIntoString(", ") + ". Their saved settings were retained.";
}

void InstrumentHost::showEditor(std::size_t track)
{
    auto& slot = slots[track];
    if (!slot.plugin)
        return;
    if (!slot.editor)
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor;
        if (slot.plugin->hasEditor())
            editor.reset(slot.plugin->createEditorIfNeeded());
        if (!editor)
            editor = std::make_unique<juce::GenericAudioProcessorEditor>(*slot.plugin);
        slot.editor = std::make_unique<HostWindow>(slot.plugin->getName());
        slot.editor->setContentOwned(editor.release(), true);
        slot.editor->centreWithSize(slot.editor->getWidth(), slot.editor->getHeight());
    }
    slot.editor->setVisible(true);
    slot.editor->toFront(true);
}

void InstrumentHost::note(std::size_t track, int key, float velocity) noexcept
{
    auto& slot = slots[track];
    const auto writing = slot.queue.write(1);
    if (writing.blockSize1 == 0 && writing.blockSize2 == 0)
        slot.flush.store(true);
    else
        writing.forEach([&](int index) { slot.notes[static_cast<std::size_t>(index)] = { key, velocity }; });
}

void InstrumentHost::panic(std::size_t track) noexcept { slots[track].flush.store(true); }
}
