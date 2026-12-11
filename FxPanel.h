#pragma once

#include "TapeState.h"
#include <juce_gui_basics/juce_gui_basics.h>

std::unique_ptr<juce::Component> createFxPanel(tape::Session&, std::function<void()> returnToTape);
