#include "Displays.h"
#include <array>
#include <utility>

DigitalDisplay::DigitalDisplay (juce::RangedAudioParameter& p, const juce::String& help) : ParameterSlider (p, help)
{
    setSliderStyle (RotaryVerticalDrag);
    setMouseDragSensitivity (500);
    setVelocityModeParameters (0.4, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
}

void DigitalDisplay::show (int p, bool e, int ms)
{
    if (p == program && e == edited && ms == milliseconds)
        return;
    program = p;
    edited = e;
    milliseconds = ms;
    repaint();
}

void DigitalDisplay::setEditable (bool shouldBe)
{
    if (std::exchange (editable, shouldBe) != shouldBe)
        setWantsKeyboardFocus (shouldBe);
}

void DigitalDisplay::digit (juce::Graphics& g, float x, float y, int value)
{
    // Segments a-g as lines; one bit each, a being the lowest.
    static constexpr float line[7][4] { { 5, 0, 31, 0 }, { 35, 4, 35, 31 }, { 35, 39, 35, 66 }, { 5, 70, 31, 70 }, { 1, 39, 1, 66 }, { 1, 4, 1, 31 }, { 5, 35, 31, 35 } };
    static constexpr int bits[] { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    const int on = value >= 0 && value < 10 ? bits[value] : (value == -2 ? 0x40 : 0); // -1 blank, -2 a dash

    const juce::Graphics::ScopedSaveState saved (g);
    g.addTransform (juce::AffineTransform::shear (-0.09f, 0.0f).translated (x + 6.0f, y));
    const auto stroke = [&g] (int s, float width)
    {
        juce::Path p;
        p.startNewSubPath (line[s][0], line[s][1]);
        p.lineTo (line[s][2], line[s][3]);
        g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    for (int s = 0; s < 7; ++s)
        if ((on >> s & 1) == 0) { g.setColour (juce::Colour (0xff340d0a)); stroke (s, 7.0f); }
    for (int s = 0; s < 7; ++s)
        if ((on >> s & 1) != 0)
        {
            g.setColour (theme::redOn.withAlpha (0.10f)); stroke (s, 21.0f); stroke (s, 15.0f); stroke (s, 11.0f);
            g.setColour (juce::Colour (0xffff5238)); stroke (s, 7.0f);
        }
}

void DigitalDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    const auto labels = area.removeFromTop (26.0f);
    g.setColour (theme::ink);
    g.setFont (theme::bold (17.0f));
    g.drawText ("Program", labels.withWidth (112.0f), juce::Justification::centred);
    g.drawText ("Delay time, ms", labels.withTrimmedLeft (118.0f), juce::Justification::centred);

    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (area, 6.0f);
    g.setColour (juce::Colour (0xff120403));
    g.fillRoundedRectangle (area.reduced (2.5f), 5.0f);

    const float y = area.getY() + (area.getHeight() - 70.0f) * 0.5f;
    digit (g, 14.0f, y, program > 9 ? program / 10 : (program > 0 ? -1 : -2));
    digit (g, 62.0f, y, program > 0 ? program % 10 : -2);
    if (edited)
        theme::led (g, { 111.0f, y + 70.0f }, 3.6f, true);

    int rest = juce::jlimit (0, 9999, milliseconds);
    for (int i = 3; i >= 0; --i, rest /= 10)
        digit (g, 127.0f + static_cast<float> (i) * 47.0f, y, milliseconds < 0 ? -2 : (rest > 0 || i == 3 ? rest % 10 : -1));

    juce::ColourGradient glass (juce::Colours::white.withAlpha (0.13f), area.getTopLeft(), juce::Colours::transparentWhite, { area.getX() + area.getWidth() * 0.3f, area.getY() + area.getHeight() * 0.5f }, false);
    g.setGradientFill (glass);
    g.fillRoundedRectangle (area.reduced (2.5f), 5.0f);
    if (hasKeyboardFocus (true))
        theme::focusRing (g, area);
}

HeadroomMeter::HeadroomMeter()
{
    setTooltip ("Level into the delay. 0 dB is a good maximum; at +3 the delay path clips.");
    setInterceptsMouseClicks (true, false);
}

int HeadroomMeter::litCount() const
{
    int n = 0;
    for (float s : steps) n += level >= s ? 1 : 0;
    return n;
}

void HeadroomMeter::update (float decibels, float seconds)
{
    level = juce::jmax (decibels, level - 26.0f * seconds);
    if (const int now = litCount(); std::exchange (lit, now) != now)
        repaint();
}

void HeadroomMeter::paint (juce::Graphics& g)
{
    static const char* const names[] { "+3", "0", "\xe2\x88\x92" "5", "\xe2\x88\x92" "10", "\xe2\x88\x92" "15", "\xe2\x88\x92" "20" };
    for (int i = 0; i < 6; ++i)
    {
        const float y = 16.0f + static_cast<float> (i) * 40.0f;
        theme::led (g, { 22.0f, y }, 6.0f, lit >= 6 - i, i > 0);
        g.setColour (theme::ink);
        g.setFont (theme::medium (16.0f));
        g.drawText (juce::String::fromUTF8 (names[i]), juce::Rectangle<float> (40.0f, y - 11.0f, 46.0f, 22.0f), juce::Justification::centredLeft);
    }
    g.setColour (theme::dim);
    g.drawText ("dB", juce::Rectangle<float> (40.0f, 243.0f, 46.0f, 22.0f), juce::Justification::centredLeft);
}
