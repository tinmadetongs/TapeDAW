#pragma once

#include "TapeState.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace tape
{
class CassetteFace final : public juce::Button
{
public:
    explicit CassetteFace(const Transport&);
    void refresh();
    void paintButton(juce::Graphics&, bool hovered, bool pressed) override;
private:
    const Transport& transport;
    double position = 0.0;
};
}
