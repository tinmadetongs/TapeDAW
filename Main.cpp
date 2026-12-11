#include "MainPanel.h"

namespace
{
class Window final : public juce::DocumentWindow
{
public:
    Window() : DocumentWindow("TapeDAW", juce::Colour(0xff333738), closeButton | minimiseButton | maximiseButton)
    {
        setUsingNativeTitleBar(true);
        setResizable(true, true);
        setResizeLimits(800, 500, 3840, 2400);
        if (auto* boundsConstrainer = getConstrainer())
            boundsConstrainer->setFixedAspectRatio(1.6);

        panel = createMainPanel().release();
        setContentOwned(panel, false);
        const auto area = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea;
        const auto width = juce::jmin(1440, area.getWidth() - 48, (area.getHeight() - 90) * 8 / 5);
        centreWithSize(juce::jmax(800, width), juce::jmax(500, width * 5 / 8));
        setVisible(true);
    }

    bool prepareToQuit() { return panel->prepareToQuit(); }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    MainPanel* panel = nullptr;
};

class App final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "TapeDAW"; }
    const juce::String getApplicationVersion() override { return TAPEDAW_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return false; }
    void initialise(const juce::String&) override { window = std::make_unique<Window>(); }
    void systemRequestedQuit() override
    {
        if (!window || window->prepareToQuit())
            quit();
    }
    void shutdown() override { window.reset(); }
private:
    std::unique_ptr<Window> window;
};
}

START_JUCE_APPLICATION(App)
