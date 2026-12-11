#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class MainPanel : public juce::Component
{
public:
    virtual bool prepareToQuit() = 0;
};

std::unique_ptr<MainPanel> createMainPanel();
