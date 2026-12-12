#include "MainPanel.h"
#include "CassetteFace.h"
#include "CassetteProject.h"
#include "FxPanel.h"
#include "AudioController.h"
#include "MidiControl.h"
#include <BinaryData.h>

#include <array>
#include <chrono>
#include <cmath>
#include <functional>

namespace
{
using namespace juce;
using namespace tape;
using Clock = std::chrono::steady_clock;

constexpr int panelWidth = 1440;
constexpr int panelHeight = 900;
constexpr std::array<int, trackCount> switchX { 51, 143, 235, 323, 413, 507, 600, 693 };
constexpr std::array<int, trackCount> knobX { 66, 158, 249, 337, 426, 519, 612, 704 };
constexpr std::array<int, trackCount> faderX { 67, 157, 249, 337, 426, 519, 611, 705 };
constexpr std::array<int, 6> transportX { 932, 1001, 1070, 1141, 1210, 1279 };

Image loadImage(const void* bytes, int size)
{
    return ImageFileFormat::loadFrom(bytes, static_cast<size_t>(size));
}

void drawAsset(Graphics& g, const Image& image, Rectangle<float> bounds)
{
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    g.drawImage(image, bounds);
}

class ArtworkSlider final : public Slider
{
public:
    ArtworkSlider(const String& name, const Image& asset, bool fader, bool large = false)
        : Slider(name),
          artwork(asset), vertical(fader), largeKnob(large)
    {
        setTitle(name);
        setSliderStyle(fader ? LinearVertical : RotaryVerticalDrag);
        setTextBoxStyle(NoTextBox, false, 0, 0);
        setRange(0.0, 1.0, 0.001);
        setSliderSnapsToMousePosition(false);
    }

    void paint(Graphics& g) override
    {
        if (vertical)
        {
            const float top = static_cast<float>((1.0 - getValue()) * (getHeight() - artwork.getHeight()));
            drawAsset(g, artwork, { 0.0f, top, static_cast<float>(artwork.getWidth()),
                                    static_cast<float>(artwork.getHeight()) });
            return;
        }

        drawAsset(g, artwork, getLocalBounds().toFloat());
        const auto angle = static_cast<float>((getValue() - 0.5) * MathConstants<double>::pi * 1.5);
        const Point<float> pivot = largeKnob ? Point<float>{ 89.0f, 92.0f } : Point<float>{ 21.5f, 17.5f };
        const float rx = largeKnob ? 78.0f : 18.0f;
        const float ry = largeKnob ? 78.0f : 14.0f;
        const auto pointAt = [&](float radius)
        {
            return pivot + Point<float>{ std::sin(angle) * rx * radius, -std::cos(angle) * ry * radius };
        };
        g.setColour(Colour(largeKnob ? 0xff151515 : 0xff454545));
        g.drawLine({ pointAt(0.96f), pointAt(largeKnob ? 0.23f : 0.25f) }, largeKnob ? 3.5f : 1.1f);
    }

private:
    Image artwork;
    bool vertical;
    bool largeKnob;
};

class ArtworkButton final : public Button
{
public:
    explicit ArtworkButton(const String& name) : Button(name) { setTitle(name); }

    std::function<void(Graphics&)> drawFace;

    void paintButton(Graphics& g, bool hovered, bool down) override
    {
        if (drawFace)
            drawFace(g);
        if (hovered || down || hasKeyboardFocus(false))
        {
            g.setColour(down ? Colours::black.withAlpha(0.28f) : Colours::white.withAlpha(0.12f));
            g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 4.0f);
        }
    }
};

class ChannelPopup final : public Component, private Timer
{
public:
    ChannelPopup(const String& name, const Track& track,
                 std::function<void(std::size_t, float)> changeBand,
                 std::function<void(float)> changePan) : model(track)
    {
        heading.setText(name + " EQ", dontSendNotification);
        heading.setFont(Font(FontOptions(18.0f).withStyle("Bold")));
        addAndMakeVisible(heading);

        constexpr std::array<const char*, eqFrequencies.size()> labels {
            "60", "150", "400", "1k", "2.4k", "6k", "15k"
        };
        for (std::size_t i = 0; i < bands.size(); ++i)
        {
            auto& band = bands[i];
            band.setTitle(String(eqFrequencies[i]) + " Hz");
            band.setSliderStyle(Slider::LinearVertical);
            band.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
            band.setRange(-12.0, 12.0, 0.1);
            band.setValue(track.eqDb[i], dontSendNotification);
            band.setDoubleClickReturnValue(true, 0.0);
            band.setColour(Slider::trackColourId, Colour(0xffbd7943));
            band.onValueChange = [this, i, changeBand]
            {
                changeBand(i, static_cast<float>(bands[i].getValue()));
            };
            addAndMakeVisible(band);

            frequencies[i].setText(labels[i], dontSendNotification);
            frequencies[i].setJustificationType(Justification::centred);
            addAndMakeVisible(frequencies[i]);
        }

        panLabel.setText("PAN", dontSendNotification);
        addAndMakeVisible(panLabel);
        pan.setTitle("Pan");
        pan.setSliderStyle(Slider::LinearHorizontal);
        pan.setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
        pan.setRange(-1.0, 1.0, 0.01);
        pan.setValue(track.pan, dontSendNotification);
        pan.setDoubleClickReturnValue(true, 0.0);
        pan.onValueChange = [this, changePan] { changePan(static_cast<float>(pan.getValue())); };
        addAndMakeVisible(pan);
        setSize(384, 252);
        startTimerHz(30);
    }

    void paint(Graphics& g) override
    {
        g.fillAll(Colour(0xff343839));
        g.setColour(Colour(0xff74716a));
        g.drawHorizontalLine(113, 20.0f, static_cast<float>(getWidth() - 20));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(14);
        heading.setBounds(area.removeFromTop(28));
        auto footer = area.removeFromBottom(32);
        panLabel.setBounds(footer.removeFromLeft(49));
        pan.setBounds(footer.reduced(5, 0));
        const auto width = area.getWidth() / static_cast<int>(bands.size());
        for (std::size_t i = 0; i < bands.size(); ++i)
        {
            auto column = area.removeFromLeft(width);
            frequencies[i].setBounds(column.removeFromBottom(25));
            bands[i].setBounds(column.reduced(5, 3));
        }
    }

private:
    void timerCallback() override
    {
        for (std::size_t i = 0; i < bands.size(); ++i)
            bands[i].setValue(model.eqDb[i], dontSendNotification);
        pan.setValue(model.pan, dontSendNotification);
    }

    const Track& model;
    Label heading, panLabel;
    std::array<Label, eqFrequencies.size()> frequencies;
    std::array<Slider, eqFrequencies.size()> bands;
    Slider pan;
};

class ExportJob final : public ThreadWithProgressWindow
{
public:
    ExportJob(File output, std::filesystem::path source, Session project, bool stems,
              Component& owner, std::function<void(String)> completion)
        : ThreadWithProgressWindow(stems ? "Export FLAC stems" : "Export master mix", true, true, 30000, {}, &owner),
          destination(std::move(output)), cassette(std::move(source)), snapshot(std::move(project)),
          exportStems(stems), complete(std::move(completion)) {}

    void run() override
    {
        try
        {
            exportCassette(destination, cassette, snapshot, exportStems, [this](double fraction)
            {
                setProgress(fraction);
                return !threadShouldExit();
            });
        }
        catch (const std::exception& failure)
        {
            error = String(failure.what());
        }
    }

    void threadComplete(bool canceled) override
    {
        auto callback = std::move(complete);
        const auto result = canceled ? String{} : error.isEmpty() ? "Exported to " + destination.getFullPathName() : error;
        delete this;
        callback(result);
    }

private:
    File destination;
    std::filesystem::path cassette;
    Session snapshot;
    bool exportStems;
    std::function<void(String)> complete;
    String error;
};

class Desk final : public Component, private Timer
{
public:
    Desk(std::function<void()> showFx, std::function<void()> refreshProject)
        : projectChanged(std::move(refreshProject))
    {
        for (std::size_t index = 0; index < trackCount; ++index)
            makeTrack(index);

        bindSlider("Master volume", faderCap, { 778, 451, 61, 413 }, session.masterLevel, true);
        auto& speed = addSlider("Varispeed", speedKnob, { 1155, 576, 180, 179 },
                                session.transport.getVarispeed(), false, true);
        mapSlider("Varispeed", speed);
        speed.setDoubleClickReturnValue(true, 0.5);
        refreshControls.push_back([this, &speed] { speed.setValue(session.transport.getVarispeed(), dontSendNotification); });
        speed.onValueChange = [this, &speed]
        {
            audio.setVarispeed(static_cast<float>(speed.getValue()));
        };

        showRackButton = &addButton("Open FX panel", { 38, 25, 224, 80 });
        showRackButton->onClick = std::move(showFx);
        addButton("Audio preferences", { 276, 25, 224, 80 }).onClick = [this]
        {
            advanceClock();
            report(audio.openSettings(*this));
            refreshTransport();
        };
        auto& midiButton = addButton("MIDI preferences", { 511, 25, 224, 80 });
        midiButton.onClick = [this] { midi.show(*this); };
        midiButton.drawFace = [](Graphics& g)
        {
            g.setGradientFill(ColourGradient(Colour(0xff4c4c4c), 0.0f, 12.0f,
                                              Colour(0xff686868), 0.0f, 67.0f, false));
            g.fillRect(10, 12, 204, 56);
            g.setColour(Colours::white);
            g.setFont(Font(FontOptions(21.0f).withStyle("Bold")));
            g.drawText("MIDI PREFERENCES", 10, 12, 204, 56, Justification::centred);
        };

        cassette.setBounds(891, 64, 489, 294);
        cassette.onClick = [this] { showCassetteMenu(); };
        addAndMakeVisible(cassette);

        constexpr std::array<const char*, 6> labels { "REC", "PLAY", "REW", "FF", "STOP", "PAUSE" };
        constexpr std::array<Command, 6> commands { Command::record, Command::play, Command::rewind,
                                                     Command::forward, Command::stop, Command::pause };
        for (std::size_t i = 0; i < labels.size(); ++i)
        {
            auto& key = addButton(labels[i], { transportX[i], 821, 62, 49 });
            key.onClick = [this, action = commands[i]] { runTransport(action, false); };
            transportKeys[i] = &key;
            midi.add(labels[i], [this, action = commands[i]](float) { runTransport(action, true); }, false,
                static_cast<int>(91 + i), [this, i]
                {
                    if (midiRejectedButton == i && Clock::now() < midiErrorUntil)
                        return 9;
                    constexpr std::array<Motion, 6> states { Motion::recording, Motion::playing,
                        Motion::rewinding, Motion::forwarding, Motion::stopped, Motion::paused };
                    constexpr std::array<int, 6> colours { 5, 21, 37, 37, 3, 13 };
                    return session.transport.motion() == states[i]
                        || (i == 0 && session.transport.recordSelected()) ? colours[i] : 1;
                });
        }

        transportKeys[0]->drawFace = [this](Graphics& g)
        {
            drawLamp(g, session.transport.recordSelected(), Colour(0xffeb4544));
        };
        transportKeys[1]->drawFace = [this](Graphics& g)
        {
            drawLamp(g, session.transport.motion() == Motion::playing, Colour(0xff91ed66));
        };
        transportKeys[5]->drawFace = [this](Graphics& g)
        {
            drawLamp(g, session.transport.motion() == Motion::paused, Colour(0xfff1df67));
        };
        midi.add("Return to zero", [this](float) { runTransport(Command::returnToZero, true); },
                 false, 89, [this] { return session.transport.positionFrames() <= 0.0 ? 37 : 1; });
        midi.add("Cassette menu", [this](float) { showCassetteMenu(); }, false);
        midi.add("Open FX panel", [this](float) { showRackButton->onClick(); }, false);
        auto& masterMute = addButton("Master mute", { 778, 425, 61, 21 });
        masterMute.onClick = [this, &masterMute]
        {
            session.masterMuted = !session.masterMuted;
            masterMute.repaint();
        };
        masterMute.drawFace = [this](Graphics& g) { drawMute(g, session.masterMuted, 61); };
        refreshControls.push_back([&masterMute] { masterMute.repaint(); });
        midi.add("Master mute", [&masterMute](float) { masterMute.onClick(); }, false, 79,
                 [this] { return session.masterMuted ? 5 : 1; });
        midi.assignPad("Varispeed", 69, [this]
        {
            return approximatelyEqual(session.transport.getVarispeed(), 0.5f) ? 21 : 1;
        }, 0.5f);
        for (int row = 1; row <= 5; ++row)
        {
            const float value = static_cast<float>(row - 1) / 4.0f;
            midi.assignPad("Master volume", row * 10 + 9, [this, value]
            {
                return session.masterLevel >= value ? 21 : 1;
            }, value);
        }
        setSize(panelWidth, panelHeight);
        startTimerHz(30);
    }

    Session& model() noexcept { return session; }
    MidiControl& midiControl() noexcept { return midi; }

    ~Desk() override
    {
        if (controlPopup != nullptr)
            controlPopup->dismiss();
    }

    bool prepareToQuit()
    {
        if (exporting)
            return false;
        const auto error = audio.command(Command::stop);
        if (error.isNotEmpty())
        {
            report(error);
            refreshTransport();
            return false;
        }
        if (quitConfirmed || audio.projectFolder() == File{} || !audio.hasProjectChanges())
            return true;
        if (!quitPrompt)
        {
            quitPrompt = true;
            const SafePointer<Desk> safe(this);
            AlertWindow::showAsync(MessageBoxOptions().withTitle("Close TapeDAW")
                .withMessage("The named project may have unsaved changes. The working cassette audio stays on disk.")
                .withButton("Quit").withButton("Cancel").withAssociatedComponent(this),
                [safe](int answer)
                {
                    if (safe == nullptr)
                        return;
                    safe->quitPrompt = false;
                    if (answer == 1)
                    {
                        safe->quitConfirmed = true;
                        JUCEApplication::getInstance()->systemRequestedQuit();
                    }
                });
        }
        return false;
    }

    void paint(Graphics& g) override
    {
        drawAsset(g, background, getLocalBounds().toFloat());
        // The original artwork has a fixed version label under the logo.
        g.setColour(Colour(0xff343839));
        g.fillRect(941, 663, 181, 66);
        g.setFont(Font(FontOptions(42.0f).withStyle("Bold Italic")));
        const auto version = "V" + String(TAPEDAW_VERSION_STRING);
        g.setColour(Colour(0xff171919));
        g.drawFittedText(version, 931, 671, 204, 57, Justification::centred, 1);
        g.setColour(Colour(0xffc8cbcb));
        g.drawFittedText(version, 929, 669, 204, 57, Justification::centred, 1);
        constexpr std::array<int, 9> meterX { 1007, 1040, 1072, 1104, 1136, 1168, 1200, 1232, 1264 };
        g.setColour(Colour(0xffe59442));
        for (std::size_t i = 0; i < meterX.size(); ++i)
            for (std::size_t side = 0; side < 2; ++side)
            {
                const auto height = 48.0f * jlimit(0.0f, 1.0f, session.meterPeaks[i][side]);
                g.fillRect(static_cast<float>(meterX[i] + 8 * static_cast<int>(side)), 467.0f - height,
                           5.0f, height);
            }
        g.setColour(Colour(0xffffcb91));
        g.setFont(Font(FontOptions(Font::getDefaultMonospacedFontName(), 25.0f, Font::plain)));
        g.drawText(String(session.transport.counter()), 1000, 507, 280, 34, Justification::centred);
        if (Clock::now() < midiErrorUntil && midiError.isNotEmpty())
        {
            g.setFont(Font(FontOptions(14.0f)));
            g.drawFittedText(midiError, 930, 760, 450, 34, Justification::centred, 2);
        }
    }

private:
    template <typename Control>
    Control& mount(std::unique_ptr<Control> control, Rectangle<int> bounds)
    {
        auto& result = *control;
        result.setBounds(bounds);
        addAndMakeVisible(result);
        controls.push_back(std::move(control));
        return result;
    }

    ArtworkButton& addButton(const String& name, Rectangle<int> bounds)
    {
        return mount(std::make_unique<ArtworkButton>(name), bounds);
    }

    ArtworkSlider& addSlider(const String& name, const Image& image, Rectangle<int> bounds, double value,
                             bool fader = false, bool large = false)
    {
        auto slider = std::make_unique<ArtworkSlider>(name, image, fader, large);
        slider->setValue(value, dontSendNotification);
        return mount(std::move(slider), bounds);
    }

    void mapSlider(const String& name, Slider& slider)
    {
        midi.add(name, [&slider](float value)
        {
            slider.setValue(slider.proportionOfLengthToValue(value), sendNotificationSync);
        }, true);
    }

    void bindSlider(const String& name, const Image& image, Rectangle<int> bounds, float& parameter,
                    bool fader = false)
    {
        auto& slider = addSlider(name, image, bounds, parameter, fader);
        mapSlider(name, slider);
        slider.onValueChange = [&slider, &parameter] { parameter = static_cast<float>(slider.getValue()); };
        refreshControls.push_back([&slider, &parameter] { slider.setValue(parameter, dontSendNotification); });
    }

    void makeTrack(std::size_t index)
    {
        auto& track = session.tracks[index];
        const String name = "Track " + String(static_cast<int>(index + 1));
        const int x = knobX[index];
        const int fx = faderX[index];
        bindSlider(name + " trim", channelKnob, { x - 21, 218, 43, 37 }, track.trim);
        bindSlider(name + " FX 1", channelKnob, { x - 21, 373, 43, 37 }, track.sends[0]);
        bindSlider(name + " FX 2", channelKnob, { x - 21, 431, 43, 37 }, track.sends[1]);

        auto& fader = addSlider(name + " volume", faderCap, { fx - 30, 535, 61, 326 }, track.activeLevel(), true);
        fader.onValueChange = [&track, &fader] { track.activeLevel() = static_cast<float>(fader.getValue()); };
        mapSlider(name + " volume", fader);
        midi.add(name + " playback level", [&track, &fader](float value)
        {
            track.playbackLevel = value;
            if (!track.armed)
                fader.setValue(value, dontSendNotification);
        }, true);
        midi.add(name + " record level", [&track, &fader](float value)
        {
            track.recordLevel = value;
            if (track.armed)
                fader.setValue(value, dontSendNotification);
        }, true);

        const auto column = static_cast<int>(index + 1);
        auto& mute = addButton(name + " mute", { x - 24, 506, 49, 21 });
        mute.setClickingTogglesState(true);
        mute.onClick = [&track, &mute] { track.muted = mute.getToggleState(); };
        mute.drawFace = [&track](Graphics& g) { drawMute(g, track.muted, 49); };
        midi.add(name + " mute", [&mute](float)
        {
            mute.setToggleState(!mute.getToggleState(), sendNotificationSync);
        }, false, 80 + column, [&track] { return track.muted ? 5 : 1; });

        auto& arm = addButton(name + " arm", { x - 24, 320, 50, 27 });
        routingControls.push_back(&arm);
        arm.setClickingTogglesState(true);
        arm.onClick = [&track, &arm, &fader]
        {
            track.armed = arm.getToggleState();
            fader.setValue(track.activeLevel(), dontSendNotification);
        };
        midi.add(name + " arm", [&arm](float)
        {
            if (arm.isEnabled())
                arm.setToggleState(!arm.getToggleState(), sendNotificationSync);
        }, false, 70 + column, [&track] { return track.armed ? 5 : 1; });
        arm.drawFace = [this, &track](Graphics& g)
        {
            drawAsset(g, track.armed ? armOn : armOff, { 0.0f, 0.0f, 50.0f, 27.0f });
        };

        auto& mode = addButton(name + " source mode", { x - 24, 270, 50, 25 });
        routingControls.push_back(&mode);
        mode.drawFace = [&track](Graphics& g)
        {
            if (track.mode != SourceMode::line)
            {
                g.setGradientFill(ColourGradient(Colour(0xff434343), 0.0f, 5.0f,
                                                  Colour(0xff2e2e2e), 0.0f, 20.0f, false));
                g.fillRoundedRectangle(4.0f, 5.0f, 42.0f, 15.0f, 3.0f);
                g.setColour(Colour(0xffdedede));
                g.setFont(Font(FontOptions(14.0f).withStyle("Bold")));
                g.drawText(modeLabel(track.mode), 0, 2, 50, 20, Justification::centred);
            }
        };
        std::array<ArtworkButton*, 3> selectors {};
        for (int i = 0; i < 3; ++i)
        {
            const auto source = static_cast<SourceMode>(i);
            auto& selector = addButton(name + " " + modeLabel(source),
                                       { switchX[index] - 9 + i * 18, 113, 18, 23 });
            routingControls.push_back(&selector);
            selector.drawFace = [this, &track, source](Graphics& g)
            {
                if (track.mode == source)
                    drawAsset(g, switchCap, { 4.0f, 0.0f, 11.0f, 21.0f });
            };
            selectors[static_cast<std::size_t>(i)] = &selector;
        }

        const auto setMode = [&track, &mode, selectors, name](SourceMode source)
        {
            track.mode = source;
            mode.setTitle(name + " source mode " + modeLabel(source));
            mode.repaint();
            for (auto* selector : selectors)
                selector->repaint();
        };
        mode.onClick = [&track, setMode] { setMode(nextMode(track.mode)); };
        for (std::size_t i = 0; i < selectors.size(); ++i)
            selectors[i]->onClick = [setMode, i] { setMode(static_cast<SourceMode>(i)); };
        midi.add(name + " source cycle", [&mode](float)
        {
            if (mode.isEnabled())
                mode.onClick();
        }, false, 60 + column, [&track]
        {
            constexpr std::array<int, 3> colours { 21, 37, 53 };
            return colours[static_cast<std::size_t>(track.mode)];
        });
        for (std::size_t i = 0; i < selectors.size(); ++i)
            midi.add(name + " " + modeLabel(static_cast<SourceMode>(i)),
                [selector = selectors[i]](float) { if (selector->isEnabled()) selector->onClick(); }, false);
        for (int row = 1; row <= 5; ++row)
        {
            const float value = static_cast<float>(row - 1) / 4.0f;
            midi.assignPad(name + " volume", row * 10 + column, [&track, value]
            {
                return track.activeLevel() >= value ? (track.armed ? 9 : 37) : 1;
            }, value);
        }
        setMode(track.mode);
        refreshControls.push_back([&track, &fader, &arm, &mute, setMode]
        {
            fader.setValue(track.activeLevel(), dontSendNotification);
            arm.setToggleState(track.armed, dontSendNotification);
            arm.repaint();
            mute.setToggleState(track.muted, dontSendNotification);
            mute.repaint();
            setMode(track.mode);
        });

        auto& eq = addButton(name + " EQ", { x - 24, 479, 51, 29 });
        midi.add(name + " EQ panel", [&eq](float) { eq.onClick(); }, false);
        midi.add(name + " pan", [&track](float value) { track.pan = 2.0f * value - 1.0f; }, true);
        for (std::size_t i = 0; i < eqFrequencies.size(); ++i)
            midi.add(name + " EQ " + String(eqFrequencies[i]) + " Hz", [&track, i](float value)
            {
                track.eqDb[i] = 24.0f * value - 12.0f;
            }, true);
        eq.onClick = [this, index, name, &eq]
        {
            const SafePointer<Desk> desk(this);
            auto popup = std::make_unique<ChannelPopup>(name, session.tracks[index],
                [desk, index](std::size_t band, float dB)
                {
                    if (desk != nullptr)
                        desk->session.tracks[index].eqDb[band] = dB;
                },
                [desk, index](float value)
                {
                    if (desk != nullptr)
                        desk->session.tracks[index].pan = value;
                });
            openPopup(std::move(popup), eq);
        };
    }

    void openPopup(std::unique_ptr<Component> popup, Component& anchor)
    {
        if (controlPopup != nullptr)
            controlPopup->dismiss();
        auto* window = getTopLevelComponent();
        const auto bounds = window->getLocalArea(&anchor, anchor.getLocalBounds());
        controlPopup = &CallOutBox::launchAsynchronously(std::move(popup), bounds, window);
    }

    static void drawMute(Graphics& g, bool muted, int width)
    {
        g.setColour(Colour(muted ? 0xff9c3024 : 0xff343839));
        g.fillRoundedRectangle(1.0f, 1.0f, static_cast<float>(width - 2), 19.0f, 3.0f);
        g.setColour(Colours::white);
        g.setFont(Font(FontOptions(12.0f)));
        g.drawText("MUTE", 0, 0, width, 21, Justification::centred);
    }

    static void drawLamp(Graphics& g, bool lit, Colour colour)
    {
        g.setColour(lit ? colour : colour.darker(2.4f));
        g.fillEllipse(47.5f, 7.5f, 7.5f, 8.0f);
    }

    static void showUnavailable(const String& title, const String& message)
    {
        AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, title, message);
    }

    void addPlaceholder(const String& title, Rectangle<int> bounds, const String& explanation)
    {
        addButton(title, bounds).onClick = [title, explanation] { showUnavailable(title, explanation); };
    }

    static void report(const String& message)
    {
        if (message.isNotEmpty())
            showUnavailable("TapeDAW", message);
    }

    enum ProjectAction { newCassette = 1, openCassette, saveCassette, saveAs, exportStems, exportMaster };

    void showCassetteMenu()
    {
        advanceClock();
        const bool available = audio.canManageCassette() && !exporting;
        PopupMenu menu;
        if (!available)
            menu.addSectionHeader("Stop the tape to manage projects");
        menu.addItem(newCassette, "New Cassette", available);
        menu.addItem(openCassette, "Open Project...", available);
        menu.addItem(saveCassette, "Save Project", available);
        menu.addItem(saveAs, "Save Project As...", available);
        menu.addSeparator();
        menu.addItem(exportStems, "Export Eight FLAC Stems...", available);
        menu.addItem(exportMaster, "Export Stereo Master Mix...", available);
        const SafePointer<Desk> safe(this);
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(cassette), [safe](int choice)
        {
            if (safe != nullptr && choice != 0 && safe->audio.canManageCassette())
                safe->projectAction(choice);
        });
    }

    void projectAction(int action)
    {
        if (action == newCassette || action == openCassette)
        {
            if (audio.hasProjectChanges())
            {
                const SafePointer<Desk> safe(this);
                AlertWindow::showAsync(MessageBoxOptions().withTitle("Switch cassettes")
                    .withMessage("Save a project first to keep your mixer settings with this cassette. "
                                 "The current working audio stays on disk.")
                    .withButton("Continue").withButton("Cancel").withAssociatedComponent(this),
                    [safe, action](int result)
                    {
                        if (safe != nullptr && result == 1)
                            safe->changeProject(action);
                    });
                return;
            }
            changeProject(action);
            return;
        }
        if (action == saveCassette && audio.projectFolder() != File{})
        {
            report(audio.saveProject(audio.projectFolder()));
            return;
        }

        const bool stems = action == exportStems;
        const bool master = action == exportMaster;
        const auto pattern = master ? "*.flac" : stems ? "" : "*.tapedaw";
        const auto title = master ? "Export Stereo Master Mix" : stems ? "Name the new stem export folder"
                                                                        : "Name the project folder";
        chooser = std::make_unique<FileChooser>(title, projectLocation(), pattern, false);
        const SafePointer<Desk> safe(this);
        chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles,
            [safe, stems, master](const FileChooser& selection)
            {
                if (safe == nullptr || selection.getResult() == File{} || !safe->audio.canManageCassette())
                    return;
                auto file = selection.getResult();
                if (master)
                    file = file.withFileExtension(".flac");
                else if (!stems)
                    file = file.withFileExtension(".tapedaw");
                if (stems || master)
                    safe->startExport(file, stems);
                else
                    report(safe->audio.saveProject(file));
            });
    }

    void changeProject(int action)
    {
        if (action == newCassette)
        {
            report(audio.newProject());
            syncProject();
            return;
        }
        chooser = std::make_unique<FileChooser>("Choose Project.xml inside a TapeDAW project",
                                                projectLocation(), "*.xml", false);
        const SafePointer<Desk> safe(this);
        chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [safe](const FileChooser& selection)
            {
                if (safe == nullptr || selection.getResult() == File{} || !safe->audio.canManageCassette())
                    return;
                const auto manifest = selection.getResult();
                report(safe->audio.openProject(manifest));
                safe->syncProject();
            });
    }

    File projectLocation() const
    {
        const auto folder = audio.projectFolder();
        return folder == File{} ? File::getSpecialLocation(File::userDocumentsDirectory) : folder.getParentDirectory();
    }

    void syncProject()
    {
        if (controlPopup != nullptr)
            controlPopup->dismiss();
        for (const auto& refresh : refreshControls)
            refresh();
        stopGesture = StopGesture{};
        cassette.refresh();
        repaint(930, 760, 450, 34);
        refreshTransport();
        projectChanged();
    }

    void startExport(const File& file, bool stems)
    {
        exporting = true;
        const SafePointer<Desk> safe(this);
        auto* job = new ExportJob(file, std::filesystem::u8path(audio.workingFolder().getFullPathName().toRawUTF8()),
                                  session, stems, *this, [safe](String result)
        {
            if (safe != nullptr)
            {
                safe->exporting = false;
                report(result);
            }
        });
        job->launchThread();
    }

    void runTransport(Command action, bool fromMidi)
    {
        const auto pressTime = std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
        const auto command = stopGesture.press(action, pressTime);
        advanceClock();
        const auto error = audio.command(command);
        if (fromMidi && error.isNotEmpty())
        {
            midiRejectedButton = static_cast<std::size_t>(action);
            midiErrorUntil = Clock::now() + std::chrono::milliseconds(1600);
            midiError = error;
        }
        else
        {
            midiRejectedButton = transportKeys.size();
            midiError.clear();
            report(error);
        }
        lastTick = Clock::now();
        refreshTransport();
    }

    void advanceClock()
    {
        const auto now = Clock::now();
        report(audio.update(std::chrono::duration<double>(now - lastTick).count()));
        lastTick = now;
    }

    void refreshTransport()
    {
        repaint(1000, 411, 285, 130);
        cassette.refresh();
        repaint(930, 760, 450, 34);
        const bool editable = !session.transport.recordSelected();
        if (editable != routingEditable)
        {
            for (auto* control : routingControls)
                control->setEnabled(editable);
            routingEditable = editable;
        }
        transportKeys[0]->repaint();
        transportKeys[1]->repaint();
        transportKeys[5]->repaint();
    }

    void timerCallback() override
    {
        advanceClock();
        refreshTransport();
        const auto* modal = Component::getCurrentlyModalComponent();
        midi.update(exporting || quitPrompt || (modal != nullptr && modal != controlPopup.getComponent()));
    }

    SafePointer<CallOutBox> controlPopup;
    Session session;
    CassetteFace cassette { session.transport };
    std::function<void()> projectChanged;
    std::unique_ptr<FileChooser> chooser;
    bool exporting = false, quitPrompt = false, quitConfirmed = false;
    StopGesture stopGesture;
    AudioController audio { session };
    MidiControl midi;
    ArtworkButton* showRackButton{};
    Clock::time_point lastTick = Clock::now(), midiErrorUntil{};
    std::size_t midiRejectedButton = 6;
    String midiError;
    Image background = loadImage(BinaryData::MainPanel_png, BinaryData::MainPanel_pngSize);
    Image faderCap = loadImage(BinaryData::FaderCap_png, BinaryData::FaderCap_pngSize);
    Image channelKnob = loadImage(BinaryData::ChannelKnob_png, BinaryData::ChannelKnob_pngSize);
    Image speedKnob = loadImage(BinaryData::SpeedKnob_png, BinaryData::SpeedKnob_pngSize);
    Image armOn = loadImage(BinaryData::button_arm_on_png, BinaryData::button_arm_on_pngSize);
    Image armOff = loadImage(BinaryData::button_arm_off_png, BinaryData::button_arm_off_pngSize);
    Image switchCap = loadImage(BinaryData::source_switch_cap_png, BinaryData::source_switch_cap_pngSize);
    std::vector<std::unique_ptr<Component>> controls;
    std::array<ArtworkButton*, 6> transportKeys {};
    std::vector<ArtworkButton*> routingControls;
    std::vector<std::function<void()>> refreshControls;
    bool routingEditable = true;
};

class ScaledPanel final : public MainPanel
{
public:
    ScaledPanel()
        : desk([this] { showRack(true); }, [this] { reloadRack(); }),
          rack(createFxPanel(desk.model(), desk.midiControl(), [this] { showRack(false); }))
    {
        addAndMakeVisible(desk);
        addChildComponent(*rack);
    }
    bool prepareToQuit() override { return desk.prepareToQuit(); }
    void paint(Graphics& g) override { g.fillAll(Colour(0xff333738)); }
    void resized() override
    {
        const auto scale = jmin(getWidth() / static_cast<float>(panelWidth),
                                getHeight() / static_cast<float>(panelHeight));
        const auto x = (getWidth() - panelWidth * scale) * 0.5f;
        const auto y = (getHeight() - panelHeight * scale) * 0.5f;
        const auto transform = AffineTransform::scale(scale).translated(x, y);
        desk.setTransform(transform);
        rack->setTransform(transform);
    }

private:
    void reloadRack()
    {
        rack->repaint();
    }

    void showRack(bool show)
    {
        desk.setVisible(!show);
        rack->setVisible(show);
    }

    Desk desk;
    std::unique_ptr<Component> rack;
};
}

std::unique_ptr<MainPanel> createMainPanel()
{
    return std::make_unique<ScaledPanel>();
}
