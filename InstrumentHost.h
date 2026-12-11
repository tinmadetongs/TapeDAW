#pragma once

#include "TapeStream.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace tape
{
class InstrumentHost
{
public:
    using Edit = std::function<bool(const std::function<void()>&)>;
    static constexpr int blockSize = 512;

    InstrumentHost();
    ~InstrumentHost();
    void show(juce::Component& owner, const Transport&, Edit edit);
    void prepare(double rate) noexcept;
    void release() noexcept;
    TrackMask assignedMask() const noexcept;
    TrackMask readyMask() const noexcept;
    TrackMask render(TrackInputs& inputs, int frames) noexcept;

    juce::String name(std::size_t track) const;
    juce::String install(std::size_t track, const juce::PluginDescription*, const Edit&, const juce::MemoryBlock* state = nullptr);
    juce::Array<juce::PluginDescription> inspect(const juce::File&);
    void writeProject(juce::XmlElement&) const;
    juce::String restoreProject(const juce::XmlElement*, bool load, Session&);
    void showEditor(std::size_t track);
    void note(std::size_t track, int key, float velocity) noexcept;
    void panic(std::size_t track) noexcept;

private:
    struct Note { int key = 0; float velocity = 0; };
    struct Slot
    {
        Slot();
        std::unique_ptr<juce::AudioPluginInstance> plugin;
        std::unique_ptr<juce::DocumentWindow> editor;
        std::unique_ptr<juce::XmlElement> pendingProject;
        std::optional<juce::PluginDescription> description;
        juce::AudioBuffer<float> audio { 2, blockSize };
        juce::MidiBuffer midi;
        juce::AbstractFifo queue { 256 };
        std::array<Note, 256> notes {};
        std::atomic<bool> flush { false }, published { false }, fault { false };
        bool prepared = false;
    };
    std::array<Slot, trackCount> slots;
    juce::AudioPluginFormatManager formats;
    std::unique_ptr<juce::DocumentWindow> window;
    std::atomic<double> rate { 0.0 };
};
}
