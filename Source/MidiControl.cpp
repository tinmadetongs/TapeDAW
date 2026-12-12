#include "MidiControl.h"
#include <algorithm>

using namespace juce;

MidiControl::MidiControl()
    : settings(File::getSpecialLocation(File::userApplicationDataDirectory)
                   .getChildFile("TapeDAW").getChildFile("midi-settings.xml"))
{
    if (auto xml = XmlDocument::parse(settings); xml && xml->hasTagName("TapeDAWMidi"))
    {
        wantedIn = xml->getStringAttribute("input");
        wantedOut = xml->getStringAttribute("output");
        surface.setToggleState(xml->getBoolAttribute("surface"), dontSendNotification);
        for (const auto* entry : xml->getChildWithTagNameIterator("Map"))
        {
            const auto key = entry->getIntAttribute("key", -1);
            if (key >= 0 && key < static_cast<int>(held.size()))
                mappings[entry->getStringAttribute("target")] = key;
        }
    }
    inputBox.onChange = [this]
    {
        wantedIn = inputBox.getSelectedId() >= 2 ? inputs[inputBox.getSelectedId() - 2].identifier : String{};
        connect();
        save();
    };
    outputBox.onChange = [this]
    {
        wantedOut = outputBox.getSelectedId() >= 2 ? outputs[outputBox.getSelectedId() - 2].identifier : String{};
        connect();
        save();
    };
    targetBox.onChange = [this] { learning.clear(); showBinding(); };
    surface.onClick = [this] { held.fill(false); nextFrame = 0; save(); };
    refresh.onClick = [this] { refreshDevices(); };
    learn.onClick = [this]
    {
        learning = targetBox.getText();
        showBinding();
    };
    clear.onClick = [this]
    {
        learning.clear();
        mappings.erase(targetBox.getText());
        save();
        showBinding();
    };
}

MidiControl::~MidiControl()
{
    if (input)
        input->stop();
    if (auto* window = dialog.getComponent())
        delete window;
}

void MidiControl::add(String name, Action action, bool continuous, int pad,
                      std::function<int()> colour)
{
    targets.push_back({ std::move(name), std::move(action), continuous });
    if (pad != 0)
        pads[static_cast<std::size_t>(pad)] = { targets.size() - 1, std::move(colour), 1.0f };
}

void MidiControl::assignPad(const String& name, int pad, std::function<int()> colour, float value)
{
    const auto found = std::find_if(targets.begin(), targets.end(), [&name](const auto& target)
    {
        return target.name == name;
    });
    jassert(found != targets.end());
    if (found != targets.end())
        pads[static_cast<std::size_t>(pad)] = { static_cast<std::size_t>(found - targets.begin()),
                                              std::move(colour), value };
}

void MidiControl::show(Component& owner)
{
    if (auto* window = dialog.getComponent())
    {
        window->toFront(true);
        return;
    }
    learning.clear();
    targetBox.clear(dontSendNotification);
    std::array<PopupMenu, 8> tracks;
    PopupMenu other;
    for (std::size_t index = 0; index < targets.size(); ++index)
    {
        const auto& name = targets[index].name;
        const auto track = name.startsWith("Track ") ? name.substring(6, 7).getIntValue() - 1 : -1;
        auto& menu = isPositiveAndBelow(track, static_cast<int>(tracks.size()))
            ? tracks[static_cast<std::size_t>(track)] : other;
        menu.addItem(static_cast<int>(index + 1), name);
    }
    for (std::size_t i = 0; i < tracks.size(); ++i)
        targetBox.getRootMenu()->addSubMenu("Track " + String(static_cast<int>(i + 1)), tracks[i]);
    targetBox.getRootMenu()->addSubMenu("Transport, master and FX rack", other);
    targetBox.setSelectedId(1, dontSendNotification);
    refreshDevices();
    showBinding();
    auto panel = std::make_unique<Component>();
    auto place = [&panel](Component& child, Rectangle<int> bounds)
    {
        panel->addAndMakeVisible(child);
        child.setBounds(bounds);
    };
    place(inputBox, { 14, 14, 250, 30 });
    place(outputBox, { 276, 14, 250, 30 });
    place(surface, { 14, 53, 315, 30 });
    place(refresh, { 396, 53, 130, 30 });
    place(targetBox, { 14, 94, 310, 30 });
    place(learn, { 336, 94, 90, 30 });
    place(clear, { 436, 94, 90, 30 });
    place(binding, { 14, 132, 512, 30 });
    place(status, { 14, 164, 512, 30 });
    panel->setSize(540, 204);
    DialogWindow::LaunchOptions options;
    options.dialogTitle = "TapeDAW MIDI Preferences";
    options.dialogBackgroundColour = Colour(0xff333738);
    options.componentToCentreAround = &owner;
    options.content.setOwned(panel.release());
    options.useNativeTitleBar = true;
    options.escapeKeyTriggersCloseButton = true;
    options.resizable = false;
    dialog = options.launchAsync();
}

void MidiControl::refreshDevices()
{
    inputs = MidiInput::getAvailableDevices();
    outputs = MidiOutput::getAvailableDevices();
    connect();
    fillPorts();
}

void MidiControl::fillPorts()
{
    const auto fill = [](ComboBox& box, const Array<MidiDeviceInfo>& devices,
                         const String& wanted, const String& label)
    {
        box.clear(dontSendNotification);
        box.addItem(label + " off", 1);
        int selected = wanted.isEmpty() ? 1 : 0;
        for (int i = 0; i < devices.size(); ++i)
        {
            box.addItem(label + " – " + devices[i].name, i + 2);
            if (devices[i].identifier == wanted)
                selected = i + 2;
        }
        box.setTextWhenNothingSelected(label + " unavailable");
        box.setSelectedId(selected, dontSendNotification);
    };
    fill(inputBox, inputs, wantedIn, "Input");
    fill(outputBox, outputs, wantedOut, "Output");
}

void MidiControl::connect()
{
    const auto available = [](const auto& list, const String& id)
    {
        return std::any_of(list.begin(), list.end(), [&id](const auto& item) { return item.identifier == id; });
    };
    if (openedIn != wantedIn || (input && !available(inputs, openedIn)))
    {
        if (input)
            input->stop();
        input.reset();
        fifo.reset();
        held.fill(false);
        openedIn.clear();
        if (available(inputs, wantedIn))
            input = MidiInput::openDevice(wantedIn, this);
        if (input)
        {
            openedIn = wantedIn;
            input->start();
        }
    }
    if (openedOut != wantedOut || (output && !available(outputs, openedOut)))
    {
        output.reset();
        openedOut.clear();
        if (available(outputs, wantedOut))
            output = MidiOutput::openDevice(wantedOut);
        if (output)
            openedOut = wantedOut;
        nextFrame = 0;
    }
    status.setText("Input " + String(input ? "connected" : wantedIn.isEmpty() ? "off" : "unavailable")
                   + "   |   Output " + String(output ? "connected" : wantedOut.isEmpty() ? "off" : "unavailable"),
                   dontSendNotification);
}

void MidiControl::save()
{
    XmlElement xml("TapeDAWMidi");
    xml.setAttribute("input", wantedIn);
    xml.setAttribute("output", wantedOut);
    xml.setAttribute("surface", surface.getToggleState());
    for (const auto& [name, key] : mappings)
    {
        auto* entry = xml.createNewChildElement("Map");
        entry->setAttribute("target", name);
        entry->setAttribute("key", key);
    }
    if (settings.getParentDirectory().createDirectory().failed() || !xml.writeTo(settings))
        status.setText("Could not save MIDI preferences.", dontSendNotification);
}

void MidiControl::showBinding()
{
    if (learning.isNotEmpty())
    {
        binding.setText("Move a CC control or press a note to map " + learning, dontSendNotification);
        return;
    }
    const auto it = mappings.find(targetBox.getText());
    if (it == mappings.end())
        binding.setText("Choose a control, then click Learn.", dontSendNotification);
    else
    {
        const auto key = it->second;
        binding.setText(String(key >= 2048 ? "CC " : "Note ") + String(key % 128)
                        + " on channel " + String((key / 128) % 16 + 1), dontSendNotification);
    }
}

void MidiControl::handleIncomingMidiMessage(MidiInput*, const MidiMessage& message)
{
    if (message.getRawDataSize() != 3)
        return;
    const auto* bytes = message.getRawData();
    const auto type = bytes[0] & 0xf0;
    if (type != 0x80 && type != 0x90 && type != 0xb0)
        return;
    const auto write = fifo.write(1);
    if (write.blockSize1 == 1)
        queue[static_cast<std::size_t>(write.startIndex1)] = { bytes[0], bytes[1], bytes[2] };
    else
        overflow.store(true);
}

void MidiControl::dispatch(Event event)
{
    const auto type = event.status & 0xf0;
    const auto channel = event.status & 15;
    const bool cc = type == 0xb0;
    const int key = (cc ? 2048 : 0) + channel * 128 + event.number;
    const bool active = type != 0x80 && (cc ? event.value >= 64 : event.value > 0);
    const bool pressed = active && !held[static_cast<std::size_t>(key)];
    held[static_cast<std::size_t>(key)] = active;
    if (surface.getToggleState() && channel == 15)
    {
        if (learning.isNotEmpty())
            return;
        if (event.number < static_cast<int>(pads.size()))
        {
            const auto& pad = pads[static_cast<std::size_t>(event.number)];
            const bool edge = event.number >= 91 || event.number % 10 == 9;
            if (pad.colour && pressed && cc == edge)
                targets[pad.target].apply(pad.value);
        }
        return;
    }

    if (learning.isNotEmpty())
    {
        if (!dialog || !dialog->isVisible())
            learning.clear();
        else if (cc || pressed)
        {
            const auto target = std::find_if(targets.begin(), targets.end(), [this](const auto& t)
            {
                return t.name == learning;
            });
            if (target == targets.end() || (target->continuous && !cc))
                return;
            for (auto it = mappings.begin(); it != mappings.end();)
                if (it->second == key)
                    it = mappings.erase(it);
                else
                    ++it;
            mappings[learning] = key;
            learning.clear();
            save();
            showBinding();
            return;
        }
    }
    for (const auto& target : targets)
    {
        const auto it = mappings.find(target.name);
        if (it != mappings.end() && it->second == key && (target.continuous ? cc : pressed))
            target.apply(static_cast<float>(event.value) / 127.0f);
    }
}

void MidiControl::update(bool suspended)
{
    const auto now = Time::getMillisecondCounterHiRes();
    if (now >= nextScan)
    {
        auto newInputs = MidiInput::getAvailableDevices();
        auto newOutputs = MidiOutput::getAvailableDevices();
        if (newInputs != inputs || newOutputs != outputs)
        {
            inputs = std::move(newInputs);
            outputs = std::move(newOutputs);
            fillPorts();
        }
        connect();
        nextScan = now + 2000.0;
    }
    const bool dropped = overflow.exchange(false);
    {
        const auto read = fifo.read(fifo.getNumReady());
        const auto consume = [&](int start, int size)
        {
            for (int i = 0; !dropped && i < size; ++i)
            {
                if (suspended && (learning.isEmpty() || dialog.getComponent() != Component::getCurrentlyModalComponent()))
                    continue;
                dispatch(queue[static_cast<std::size_t>(start + i)]);
            }
        };
        consume(read.startIndex1, read.blockSize1);
        consume(read.startIndex2, read.blockSize2);
    }
    if (suspended || dropped)
        held.fill(false);
    if (dropped)
        status.setText("MIDI queue full. Move or press the control again.", dontSendNotification);

    if (!output || !surface.getToggleState())
        return;
    const bool full = now >= nextFrame;
    for (int i = 0; i < static_cast<int>(pads.size()); ++i)
    {
        const auto& pad = pads[static_cast<std::size_t>(i)];
        if (!pad.colour)
            continue;
        const int colour = pad.colour();
        if (full || colour != lastColours[static_cast<std::size_t>(i)])
        {
            const bool edge = i >= 91 || i % 10 == 9;
            output->sendMessageNow(edge ? MidiMessage::controllerEvent(16, i, colour)
                                        : MidiMessage::noteOn(16, i, static_cast<uint8>(colour)));
            lastColours[static_cast<std::size_t>(i)] = colour;
        }
    }
    if (full)
        nextFrame = now + 1000.0;
}
