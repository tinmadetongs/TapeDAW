#pragma once

#include "TapeStream.h"
#include "InstrumentHost.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace tape
{
class AudioController final : private juce::AudioIODeviceCallback
{
public:
    explicit AudioController(Session&);
    ~AudioController() override;

    juce::String command(Command);
    void setVarispeed(float normalized);
    juce::String update(double elapsedSeconds);
    void openInstruments(juce::Component& owner);
    bool canManageCassette() const noexcept;
    bool hasProjectChanges() const;
    juce::File projectFolder() const { return project; }
    juce::File workingFolder() const;
    juce::String newProject();
    juce::String openProject(const juce::File&, bool restorePlugins);
    juce::String saveProject(const juce::File&);
    juce::String openSettings(juce::Component& owner);

private:
    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const*, int, int,
                                          const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    void audioDeviceError(const juce::String&) override;

    juce::String finishStream();
    juce::String startStream(const RecordRouting&);
    void publishLevels();
    void publishInputs();
    void savePreferences();
    juce::XmlElement cassetteSettings() const;
    juce::String replaceCassette(const juce::File&, bool);
    TrackMask missingInputs(TrackMask) const;
    juce::String inputDeviceKey() const;
    void decayMeters(const MeterPeaks&, double elapsedSeconds);

    Session& session;
    LiveMonitor monitor;
    EffectsBus effects;
    InstrumentHost instruments;
    std::shared_ptr<juce::AudioDeviceManager> devices = std::make_shared<juce::AudioDeviceManager>();
    juce::Component::SafePointer<juce::DialogWindow> settings;
    std::unique_ptr<TrackStorage> storage;
    std::unique_ptr<TapeStream> stream;
    std::atomic<TapeStream*> audioStream { nullptr };
    std::atomic<bool> processing { false };
    std::atomic<unsigned> deviceRevision { 0 };
    std::atomic<unsigned> activeRevision { 0 };
    TrackMask recordingInputs = 0;
    using Routes = std::array<std::array<int, 2>, trackCount>;
    Routes routes {};
    juce::String routeDevice;
    juce::File preferences, appFolder, project;
    juce::String workspaceId, savedSettings;
    unsigned savedGeneration = 0;
    std::array<std::atomic<unsigned>, trackCount> callbackRoutes {};
    std::atomic<unsigned> routingRevision { 0 };
    std::atomic<double> deviceRate { 0.0 };
    juce::String deviceError;
    juce::String storageError;
    juce::String startupMessage;
};
}
