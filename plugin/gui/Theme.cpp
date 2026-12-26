#include "Theme.h"
#include "RackDelayFonts.h"

namespace theme
{
namespace
{
juce::Typeface::Ptr mediumFace() { static const auto f = juce::Typeface::createSystemTypefaceFor (RackDelayFonts::BarlowMedium_ttf, RackDelayFonts::BarlowMedium_ttfSize); return f; }
juce::Typeface::Ptr boldFace() { static const auto f = juce::Typeface::createSystemTypefaceFor (RackDelayFonts::BarlowBold_ttf, RackDelayFonts::BarlowBold_ttfSize); return f; }
}

juce::Font medium (float size) { return juce::Font (juce::FontOptions (mediumFace()).withPointHeight (size)); }
juce::Font bold (float size) { return juce::Font (juce::FontOptions (boldFace()).withPointHeight (size)); }

void led (juce::Graphics& g, juce::Point<float> c, float r, bool on, bool green)
{
    const auto lit = green ? greenOn : redOn;
    const auto disc = [&] (float radius) { return juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c); };
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (lit.withAlpha (0.55f), c, lit.withAlpha (0.0f), c.translated (r * 3.0f, 0.0f), true));
        g.fillEllipse (disc (r * 3.0f));
    }
    g.setColour (juce::Colours::black);
    g.fillEllipse (disc (r + 1.0f));
    g.setColour (on ? lit : (green ? greenOff : redOff));
    g.fillEllipse (disc (r));
    g.setColour (juce::Colours::white.withAlpha (on ? 0.8f : 0.18f));
    g.fillEllipse (juce::Rectangle<float> (r * 0.7f, r * 0.7f).withCentre (c.translated (-r * 0.3f, -r * 0.35f)));
}

void key (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, bool down, bool highlighted)
{
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (area.translated (down ? 0.5f : 2.0f, down ? 1.0f : 4.0f), 4.0f);
    if (down)
        area = area.translated (0.0f, 2.0f);
    g.setColour (highlighted ? colour.brighter (0.12f) : colour);
    g.fillRoundedRectangle (area, 4.0f);
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (down ? 0.12f : 0.4f), area.getTopLeft(), juce::Colours::black.withAlpha (0.28f), area.getBottomRight(), false);
    sheen.addColour (0.5, juce::Colours::transparentWhite);
    g.setGradientFill (sheen);
    g.fillRoundedRectangle (area, 4.0f);
}

void focusRing (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (accent);
    g.drawRoundedRectangle (area.reduced (1.0f), 5.0f, 2.0f);
}

LookAndFeel::LookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, panel);
    setColour (juce::PopupMenu::textColourId, ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff17181a));
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TextButton::textColourOnId, ink);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, ink);
    setColour (juce::AlertWindow::outlineColourId, accent);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff17181a));
    setColour (juce::TextEditor::textColourId, ink);
    setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.6f));
    setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextEditor::outlineColourId, dim);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff17181a));
    setColour (juce::TooltipWindow::textColourId, ink);
    setColour (juce::TooltipWindow::outlineColourId, dim);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int height) { return medium (juce::jmin (18.0f, static_cast<float> (height) * 0.5f)); }

juce::Typeface::Ptr LookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return f.isBold() ? boldFace() : mediumFace();
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down)
{
    const auto area = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? colour.brighter (0.25f) : (over ? colour.brighter (0.12f) : colour));
    g.fillRoundedRectangle (area, 4.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (area, 4.0f, 1.0f);
    if (b.hasKeyboardFocus (true))
        focusRing (g, b.getLocalBounds().toFloat());
}
} // namespace theme
