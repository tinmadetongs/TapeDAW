#include "CassetteFace.h"
#include <cmath>

namespace tape
{
namespace
{
using namespace juce;

void reel(Graphics& g, Point<float> centre, float radius, double angle)
{
    const auto circle = [centre](float r) { return Rectangle<float>(r * 2, r * 2).withCentre(centre); };
    g.setColour(Colour(0xff111214));
    g.fillEllipse(circle(51));
    g.setColour(Colour(0xff302820));
    g.fillEllipse(circle(radius));
    for (float r = radius - 1; r > 23; r -= 2.1f)
    {
        g.setColour(Colour(0xff564439).withAlpha(0.35f));
        g.drawEllipse(circle(r), 0.55f);
    }

    g.setColour(Colour(0xffb2b2a8).withAlpha(0.72f));
    g.drawEllipse(circle(26), 2.0f);
    for (int i = 0; i < 12; ++i)
    {
        Path spoke;
        spoke.addRoundedRectangle(centre.x - 1.15f, centre.y - 26.5f, 2.3f, 5.3f, 0.7f);
        spoke.applyTransform(AffineTransform::rotation(static_cast<float>(angle + i * MathConstants<double>::pi / 6),
                                                        centre.x, centre.y));
        g.fillPath(spoke);
    }
    g.setGradientFill(ColourGradient(Colour(0xffe0dfd3), centre.x, centre.y - 20,
                                     Colour(0xff6d6d67), centre.x, centre.y + 21, false));
    g.fillEllipse(circle(22));
    g.setColour(Colour(0xff25282b));
    g.fillEllipse(circle(15));
    for (int i = 0; i < 6; ++i)
    {
        Path lug;
        lug.addRoundedRectangle(centre.x - 2.2f, centre.y - 18.5f, 4.4f, 8.0f, 1.0f);
        lug.applyTransform(AffineTransform::rotation(static_cast<float>(angle + i * MathConstants<double>::pi / 3),
                                                       centre.x, centre.y));
        g.setColour(i == 0 ? Colour(0xffe6af62) : Colour(0xffd5d3c7));
        g.fillPath(lug);
    }
    g.setColour(Colour(0xffa4a39a));
    g.drawEllipse(circle(22), 1.0f);
}
}

CassetteFace::CassetteFace(const Transport& state) : Button("Cassette project menu"), transport(state)
{
    setTitle("Cassette project menu");
    setTooltip("Open cassette project and export options");
}

void CassetteFace::refresh()
{
    const auto now = transport.positionFrames();
    if (std::abs(now - position) >= 1.0)
    {
        position = now;
        repaint();
    }
}

void CassetteFace::paintButton(juce::Graphics& g, bool hovered, bool pressed)
{
    using namespace juce;
    const auto box = getLocalBounds().toFloat();
    g.setGradientFill(ColourGradient(Colour(0xff0b0b0c), box.getX(), box.getY(),
                                     Colour(0xff26292a), box.getX(), box.getBottom(), false));
    g.fillRoundedRectangle(box, 6.0f);

    const auto shell = box.reduced(19.0f, 16.0f);
    g.setColour(Colour(0xff080809));
    g.fillRoundedRectangle(shell.translated(0, 4), 14.0f);
    g.setGradientFill(ColourGradient(Colour(0xff4d4e50), shell.getX(), shell.getY(),
                                     Colour(0xff202122), shell.getX(), shell.getBottom(), false));
    g.fillRoundedRectangle(shell, 14.0f);
    g.setColour(Colour(0xff6c6d6b));
    g.drawRoundedRectangle(shell.reduced(0.8f), 13.0f, 1.0f);
    for (float y = shell.getY() + 9; y < shell.getBottom() - 7; y += 3.0f)
    {
        g.setColour(Colours::black.withAlpha(0.17f));
        g.drawHorizontalLine(static_cast<int>(y), shell.getX() + 12, shell.getRight() - 12);
    }

    const auto label = shell.reduced(20.0f, 19.0f).withTrimmedBottom(38.0f);
    g.setColour(Colour(0xff1c1d1f));
    g.fillRoundedRectangle(label, 5.0f);
    g.setColour(Colour(0xffdfcda1));
    g.setFont(Font(FontOptions(20.0f).withStyle("Bold")));
    g.drawText("TAPE DAW", label.toNearestInt().reduced(13).removeFromTop(24), Justification::centredLeft);
    g.setFont(Font(FontOptions(14.0f)));
    g.drawText("TYPE II   /   C60", label.toNearestInt().reduced(13).removeFromTop(24), Justification::centredRight);

    const Rectangle<float> window(label.getX() + 12, label.getY() + 45, label.getWidth() - 24, 106);
    g.setColour(Colour(0xff0f1011));
    g.fillRoundedRectangle(window, 5.0f);
    const Point<float> left(window.getX() + window.getWidth() * 0.25f, window.getCentreY());
    const Point<float> right(window.getX() + window.getWidth() * 0.75f, window.getCentreY());
    const double progress = position / tapeEnd;
    const float supply = static_cast<float>(std::sqrt(23.0 * 23.0 + (46.0 * 46.0 - 23.0 * 23.0) * (1.0 - progress)));
    const float takeUp = static_cast<float>(std::sqrt(23.0 * 23.0 + (46.0 * 46.0 - 23.0 * 23.0) * progress));
    g.setColour(Colour(0xff4c3a2c));
    g.drawLine(left.x, left.y + supply, right.x, right.y + takeUp, 2.0f);
    reel(g, left, supply, progress * 420000.0 / (46.0 + supply));
    reel(g, right, takeUp, progress * 420000.0 / (23.0 + takeUp) + 0.24);
    g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.11f), window.getX(), window.getY(),
                                     Colours::transparentWhite, window.getRight(), window.getBottom(), false));
    g.fillRoundedRectangle(window, 5.0f);
    g.setColour(Colour(0xff505354));
    g.drawRoundedRectangle(window, 5.0f, 1.0f);

    Path throat;
    const auto y = shell.getBottom() - 9;
    throat.startNewSubPath(shell.getCentreX() - 114, y);
    throat.lineTo(shell.getCentreX() - 101, y - 37);
    throat.lineTo(shell.getCentreX() + 101, y - 37);
    throat.lineTo(shell.getCentreX() + 114, y);
    throat.closeSubPath();
    g.setColour(Colour(0xff1a1b1d));
    g.fillPath(throat);
    for (const auto x : {shell.getX() + 13, shell.getRight() - 13})
        for (const auto screwY : {shell.getY() + 13, shell.getBottom() - 13})
        {
            g.setColour(Colour(0xff151617));
            g.fillEllipse(x - 4, screwY - 4, 8, 8);
            g.setColour(Colour(0xff6a6a67));
            g.drawLine(x - 2, screwY + 1.5f, x + 2, screwY - 1.5f, 1);
        }
    if (hovered || pressed || hasKeyboardFocus(false))
    {
        g.setColour(Colour(0xffddab65).withAlpha(pressed ? 0.85f : 0.55f));
        g.drawRoundedRectangle(box.reduced(1), 6, 1);
    }
}
}
