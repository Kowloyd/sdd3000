#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

/** Colours, lettering and shared drawing of the front panel. An original design in the manner of
    early-1980s studio racks: it uses no manufacturer's name, logo or artwork.               */
namespace theme
{
inline const juce::Colour ink { 0xffe9e4d8 }, dim { 0xffb0aa9d }, accent { 0xffe8743b }, panel { 0xff26272a };
inline const juce::Colour strip { 0xffd8d1c1 }, stripInk { 0xff2b2924 }, stripDim { 0xff5b554a }, stripKey { 0xffc3bba9 };
inline const juce::Colour redOn { 0xffff3b28 }, redOff { 0xff43201b }, greenOn { 0xff5fdc6c }, greenOff { 0xff1f3a24 };

juce::Font medium (float size);
juce::Font bold (float size);

void led (juce::Graphics&, juce::Point<float> centre, float radius, bool on, bool green = false);

/** A cream or coloured key with a drop shadow. `down` lets it sink. */
void key (juce::Graphics&, juce::Rectangle<float>, juce::Colour, bool down, bool highlighted);

/** Outline of the control that has the keyboard. */
void focusRing (juce::Graphics&, juce::Rectangle<float>);

/** Menus, dialogs, tooltips and the preset bar. */
class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();

    juce::Font getTextButtonFont (juce::TextButton&, int height) override;
    juce::Font getPopupMenuFont() override { return medium (16.0f); }
    juce::Font getAlertWindowTitleFont() override { return bold (20.0f); }
    juce::Font getAlertWindowMessageFont() override { return medium (16.0f); }
    juce::Font getAlertWindowFont() override { return medium (16.0f); }
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};
} // namespace theme
