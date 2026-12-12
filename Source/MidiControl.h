#pragma once

#include <array>
#include <functional>
#include <map>
#include <vector>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

class MidiControl final : private juce::MidiInputCallback
{
public:
    MidiControl();
    ~MidiControl() override;

    using Action = std::function<void(float)>;
    void add(juce::String name, Action, bool continuous, int pad = 0,
             std::function<int()> colour = {});
    void show(juce::Component&);
    void update(bool suspended);
    void assignPad(const juce::String& name, int pad, std::function<int()> colour,
                   float value = 1.0f);

private:
    struct Target
    {
        juce::String name;
        Action apply;
        bool continuous;
    };

    struct Pad
    {
        std::size_t target{};
        std::function<int()> colour;
        float value = 1.0f;
    };

    struct Event { int status, number, value; };
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage&) override;
    void refreshDevices();
    void connect();
    void save();
    void dispatch(Event);
    void showBinding();
    void fillPorts();

    juce::File settings;
    juce::Array<juce::MidiDeviceInfo> inputs, outputs;
    juce::String wantedIn, wantedOut, openedIn, openedOut;
    std::unique_ptr<juce::MidiInput> input;
    std::unique_ptr<juce::MidiOutput> output;
    juce::Component::SafePointer<juce::DialogWindow> dialog;
    juce::ComboBox inputBox, outputBox, targetBox;
    juce::ToggleButton surface {"Launchpad bridge (channel 16)"};
    juce::TextButton refresh {"Rescan ports"}, learn {"Learn"}, clear {"Clear"};
    juce::Label binding, status;
    std::vector<Target> targets;
    std::map<juce::String, int> mappings;
    std::array<Pad, 100> pads{};
    std::array<int, 100> lastColours{};
    std::array<bool, 4096> held{};
    std::array<Event, 512> queue{};
    juce::AbstractFifo fifo { static_cast<int>(queue.size()) };
    std::atomic<bool> overflow { false };
    juce::String learning;
    double nextScan = 0, nextFrame = 0;
};
