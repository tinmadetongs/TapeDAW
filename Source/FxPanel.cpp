#include "FxPanel.h"
#include "MidiControl.h"
#include <BinaryData.h>

namespace
{
using namespace juce;
using namespace tape;

Image asset(const void* data, int size)
{
    return ImageFileFormat::loadFrom(data, static_cast<std::size_t>(size));
}

class RackKnob final : public Slider
{
public:
    RackKnob(const String& name, Image image, float& parameter, double low, double high,
             double step, std::function<void()> changed)
        : Slider(name), artwork(std::move(image))
    {
        setTitle(name);
        setSliderStyle(RotaryVerticalDrag);
        setTextBoxStyle(NoTextBox, false, 0, 0);
        setRange(low, high, step);
        setValue(parameter, dontSendNotification);
        setDoubleClickReturnValue(true, parameter);
        onValueChange = [this, &parameter, changed = std::move(changed)]
        {
            parameter = static_cast<float>(getValue());
            if (changed)
                changed();
        };
    }

    void paint(Graphics& g) override
    {
        const auto angle = static_cast<float>((valueToProportionOfLength(getValue()) - 0.5)
                                                * MathConstants<double>::pi * 1.5);
        const auto face = getLocalBounds().toFloat().reduced(4.0f);
        const auto centre = face.getCentre();
        const auto transform = AffineTransform::scale(face.getWidth() / artwork.getWidth(),
                                                      face.getHeight() / artwork.getHeight())
                                   .translated(face.getX(), face.getY())
                                   .rotated(angle, centre.x, centre.y);
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImageTransformed(artwork, transform);
        if (hasKeyboardFocus(false))
        {
            g.setColour(Colours::white.withAlpha(0.65f));
            g.drawEllipse(face, 1.0f);
        }
    }

private:
    Image artwork;
};

class RackButton final : public Button
{
public:
    RackButton(const String& name, bool& value, Image off, Image on)
        : Button(name), offImage(std::move(off)), onImage(std::move(on)), state(value)
    {
        setTitle(name);
        setClickingTogglesState(true);
        setToggleState(state, dontSendNotification);
        onClick = [this] { state = getToggleState(); };
    }

    void paintButton(Graphics& g, bool hovered, bool down) override
    {
        g.drawImage(state ? onImage : offImage, getLocalBounds().toFloat());
        if (hovered || down || hasKeyboardFocus(false))
        {
            g.setColour(Colours::white.withAlpha(down ? 0.23f : 0.12f));
            g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(2.0f), 8.0f);
        }
    }

private:
    Image offImage, onImage;
    bool& state;
};

class TapeMainButton final : public Button
{
public:
    TapeMainButton() : Button("TAPE MAIN") { setTitle("Return to tape main"); }

    void paintButton(Graphics& g, bool hovered, bool down) override
    {
        if (hovered || down || hasKeyboardFocus(false))
        {
            g.setColour(Colours::white.withAlpha(down ? 0.23f : 0.12f));
            g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(4.0f), 4.0f);
        }
    }
};

class Rack final : public Component, private Timer
{
public:
    Rack(Session& session, MidiControl& midiControl, std::function<void()> returnToTape)
        : model(session), fx(session.fx), midi(midiControl)
    {
        auto& tape = session.tape;
        knob("Hall time", medium, { 463, 163, 68, 66 }, fx.hallTime, 0.1, 5, 0.1, true);
        knob("Hall size", medium, { 607, 162, 68, 66 }, fx.hallSize, 0.1, 10, 0.1, true);
        knob("Hall quality", medium, { 759, 161, 68, 66 }, fx.hallQuality, 0, 1, 0.01, true);
        button("Hall bypass", { 1219, 186, 150, 65 }, fx.hallBypassed, bypassOff, bypassOn);

        knob("Analog delay time", large, { 580, 347, 91, 91 }, fx.delayTime, 60, 250, 1);
        knob("Analog delay quality", large, { 770, 346, 91, 91 }, fx.delayQuality, 0, 1, 0.01);
        button("Analog delay power", { 1292, 377, 63, 63 }, fx.delayEnabled, powerOff, powerOn);

        knob("Chorus width", large, { 149, 519, 86, 86 }, fx.chorusWidth, 0, 1, 0.01);
        knob("Chorus depth", large, { 347, 518, 86, 86 }, fx.chorusDepth, 0, 1, 0.01);
        knob("Chorus delay", large, { 571, 516, 86, 86 }, fx.chorusDelay, 5, 40, 0.5);
        knob("Chorus feedback", large, { 808, 519, 86, 86 }, fx.chorusFeedback, 0, 0.75, 0.005);
        button("Chorus bypass", { 1224, 550, 150, 65 }, fx.chorusBypassed, bypassOff, bypassOn);

        knob("Wow rate", small, { 660, 677, 55, 49 }, tape.wowRate);
        knob("Wow depth", small, { 659, 747, 55, 49 }, tape.wow);
        knob("Flutter rate", small, { 777, 675, 55, 49 }, tape.flutterRate);
        knob("Flutter depth", small, { 776, 745, 55, 49 }, tape.flutter);
        knob("Saturation drive", small, { 893, 674, 55, 49 }, tape.saturation);
        knob("Saturation tone", small, { 892, 744, 55, 49 }, tape.saturationTone);
        knob("Hiss level", small, { 1000, 674, 55, 49 }, tape.hiss);
        knob("Hiss tone", small, { 999, 744, 55, 49 }, tape.hissTone);
        knob("Frequency roll-off", small, { 1095, 703, 55, 49 }, tape.rolloff);

        tapeMain.setBounds(1132, 7, 231, 83);
        tapeMain.onClick = std::move(returnToTape);
        addAndMakeVisible(tapeMain);
        midi.add("Return to main panel", [this](float) { tapeMain.onClick(); }, false);
        for (std::size_t bus = 0; bus < sendSelectors.size(); ++bus)
            addSendSelector(bus, 48 + static_cast<int>(bus) * 428);
        for (std::size_t processor = 0; processor < returnSelectors.size(); ++processor)
            addReturnSelector(processor, 48 + static_cast<int>(processor) * 428);
        updateReturnChoices();
        setSize(1440, 900);
        startTimerHz(12);
    }

    void paint(Graphics& g) override
    {
        g.setImageResamplingQuality(Graphics::highResamplingQuality);
        g.drawImage(background, getLocalBounds().toFloat());
        g.setColour(Colour(0xff9baaa0));
        g.setFont(Font(FontOptions("Consolas", 18.0f, Font::bold)));
        g.drawText("TIME:", 108, 149, 56, 20, Justification::centredLeft);
        g.drawText("SIZE:", 108, 171, 56, 20, Justification::centredLeft);
        g.drawText("QUALITY:", 108, 193, 89, 20, Justification::centredLeft);
        g.setFont(Font(FontOptions("Consolas", 18.0f, Font::italic)));
        g.drawText(String(fx.hallTime, 1) + "s", 165, 149, 196, 20, Justification::centredLeft);
        g.drawText(String(fx.hallSize, 1), 165, 171, 196, 20, Justification::centredLeft);
        g.drawText(String(fx.hallQuality, 2), 196, 193, 165, 20, Justification::centredLeft);
    }

private:
    void addSendSelector(std::size_t bus, int x)
    {
        auto& label = sendLabels[bus];
        auto& selector = sendSelectors[bus];
        label.setText("FX " + String(static_cast<int>(bus + 1)) + " processor", dontSendNotification);
        label.setBounds(x, 824, 165, 28);
        selector.setBounds(x + 171, 824, 190, 28);
        selector.setTitle(label.getText());
        selector.addItem("Off", 1);
        for (std::size_t processor = 0; processor < processorNames.size(); ++processor)
            selector.addItem(processorNames[processor], static_cast<int>(processor + 2));
        selector.setSelectedId(static_cast<int>(fx.routing.sends[bus]) + 1, dontSendNotification);
        selector.onChange = [this, bus]
        {
            auto& box = sendSelectors[bus];
            if (model.transport.recordSelected())
                box.setSelectedId(static_cast<int>(fx.routing.sends[bus]) + 1, dontSendNotification);
            else
                fx.routing.sends[bus] = static_cast<FxProcessor>(jmax(0, box.getSelectedId() - 1));
        };
        addAndMakeVisible(label);
        addAndMakeVisible(selector);
        midi.add(label.getText(), [this, bus](float value)
        {
            sendSelectors[bus].setSelectedId(1 + roundToInt(value * 3.0f), sendNotificationSync);
        }, true);
    }

    void addReturnSelector(std::size_t processor, int x)
    {
        auto& label = returnLabels[processor];
        auto& box = returnSelectors[processor];
        label.setText(String(processorNames[processor]) + " return", dontSendNotification);
        label.setBounds(x, 859, 165, 28);
        box.setBounds(x + 171, 859, 190, 28);
        box.setTitle(label.getText());
        box.addItem("Disconnected", 1);
        for (int i = 0; i < static_cast<int>(trackCount); ++i)
            box.addItem("Input " + String(i + 1), i + 2);
        box.setSelectedId(fx.routing.returns[processor] + 2, dontSendNotification);
        box.onChange = [this, processor]
        {
            auto& selector = returnSelectors[processor];
            auto& route = fx.routing.returns[processor];
            const auto selected = jmax(-1, selector.getSelectedId() - 2);
            const bool occupied = selected >= 0 && selected != route
                                  && fx.routing.isReturn(static_cast<std::size_t>(selected));
            if (model.transport.recordSelected() || occupied)
                selector.setSelectedId(route + 2, dontSendNotification);
            else
                route = selected;
            updateReturnChoices();
        };
        addAndMakeVisible(label);
        addAndMakeVisible(box);
        midi.add(label.getText(), [this, processor](float value)
        {
            returnSelectors[processor].setSelectedId(1 + roundToInt(value * trackCount), sendNotificationSync);
        }, true);
    }

    void updateReturnChoices()
    {
        for (std::size_t processor = 0; processor < returnSelectors.size(); ++processor)
            for (int i = 0; i < static_cast<int>(trackCount); ++i)
                returnSelectors[processor].setItemEnabled(i + 2, i == fx.routing.returns[processor]
                    || !fx.routing.isReturn(static_cast<std::size_t>(i)));
    }

    void timerCallback() override
    {
        const auto editable = !model.transport.recordSelected();
        for (std::size_t i = 0; i < sendSelectors.size(); ++i)
        {
            sendSelectors[i].setEnabled(editable);
            sendSelectors[i].setSelectedId(static_cast<int>(fx.routing.sends[i]) + 1, dontSendNotification);
        }
        for (std::size_t i = 0; i < returnSelectors.size(); ++i)
        {
            returnSelectors[i].setEnabled(editable);
            returnSelectors[i].setSelectedId(fx.routing.returns[i] + 2, dontSendNotification);
        }
        updateReturnChoices();
        for (const auto& sync : synchronize)
            sync();
    }

    void knob(const String& name, const Image& artwork, Rectangle<int> area, float& value,
              double low = 0, double high = 1, double step = 0.001, bool display = false)
    {
        std::function<void()> changed;
        if (display)
            changed = [this] { repaint(82, 138, 311, 89); };
        auto control = std::make_unique<RackKnob>(name, artwork, value, low, high, step, std::move(changed));
        auto* slider = control.get();
        midi.add(name, [slider](float level)
        {
            slider->setValue(slider->proportionOfLengthToValue(level), sendNotificationSync);
        }, true);
        synchronize.push_back([this, slider, &value, display]
        {
            if (approximatelyEqual(static_cast<float>(slider->getValue()), value))
                return;
            slider->setValue(value, dontSendNotification);
            if (display)
                repaint(82, 138, 311, 89);
        });
        control->setBounds(area.expanded(4));
        addAndMakeVisible(*control);
        controls.push_back(std::move(control));
    }

    void button(const String& name, Rectangle<int> area, bool& state, const Image& off, const Image& on)
    {
        auto control = std::make_unique<RackButton>(name, state, off, on);
        auto* buttonControl = control.get();
        midi.add(name, [buttonControl](float)
        {
            buttonControl->setToggleState(!buttonControl->getToggleState(), sendNotificationSync);
        }, false);
        synchronize.push_back([buttonControl, &state]
        {
            buttonControl->setToggleState(state, dontSendNotification);
        });
        control->setBounds(area);
        addAndMakeVisible(*control);
        controls.push_back(std::move(control));
    }

    Session& model;
    FxRackSettings& fx;
    MidiControl& midi;
    std::vector<std::function<void()>> synchronize;
    static constexpr std::array<const char*, fxProcessorCount> processorNames {
        "Hall Reverb", "Analog Delay", "Chorus / Flanger"
    };
    std::array<Label, 2> sendLabels;
    std::array<ComboBox, 2> sendSelectors;
    std::array<Label, fxProcessorCount> returnLabels;
    std::array<ComboBox, fxProcessorCount> returnSelectors;
    Image background = asset(BinaryData::FX_Background_png, BinaryData::FX_Background_pngSize);
    Image large = asset(BinaryData::fx_knob_large_png, BinaryData::fx_knob_large_pngSize);
    Image medium = asset(BinaryData::fx_knob_medium_png, BinaryData::fx_knob_medium_pngSize);
    Image small = asset(BinaryData::fx_knob_small_png, BinaryData::fx_knob_small_pngSize);
    Image bypassOff = asset(BinaryData::fx_bypass_off_png, BinaryData::fx_bypass_off_pngSize);
    Image bypassOn = asset(BinaryData::fx_bypass_on_png, BinaryData::fx_bypass_on_pngSize);
    Image powerOff = asset(BinaryData::delay_power_off_png, BinaryData::delay_power_off_pngSize);
    Image powerOn = asset(BinaryData::delay_power_on_png, BinaryData::delay_power_on_pngSize);
    std::vector<std::unique_ptr<Component>> controls;
    TapeMainButton tapeMain;
};
}

std::unique_ptr<juce::Component> createFxPanel(tape::Session& session, MidiControl& midi, std::function<void()> back)
{
    return std::make_unique<Rack>(session, midi, std::move(back));
}
