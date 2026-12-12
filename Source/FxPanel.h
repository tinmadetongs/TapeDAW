#pragma once

#include "TapeState.h"
#include <juce_gui_basics/juce_gui_basics.h>

class MidiControl;

std::unique_ptr<juce::Component> createFxPanel(tape::Session&, MidiControl&, std::function<void()> returnToTape);
