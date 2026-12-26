#pragma once
#include "Theme.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

/** What every control shares: its parameter, right-click menu and drag gestures. */
class ParameterSlider : public juce::Slider
{
public:
    ParameterSlider (juce::RangedAudioParameter&, const juce::String& help);

    void mouseDown (const juce::MouseEvent&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

    /** Asks for a value in a small text box over the control. */
    void typeValue();

    /** One complete change, which the host records as a single gesture. */
    void setOnce (float value);

protected:
    juce::RangedAudioParameter& parameter;
    juce::SliderParameterAttachment attachment;

private:
    void showMenu();
    std::unique_ptr<juce::TextEditor> editor;
};

/** Fluted knob with a printed 0-10 scale. Drag up or down, Shift or Cmd/Ctrl for fine steps,
    double-click to reset. While it is used, its label shows the value.                    */
class Knob final : public ParameterSlider
{
public:
    Knob (juce::RangedAudioParameter&, const juce::String& label, float radius, const juce::String& help);

    /** The component needed for a knob centred at the given point. */
    void centreAt (int x, int y);

    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseEnter (const juce::MouseEvent& e) override { Slider::mouseEnter (e); repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { Slider::mouseExit (e); repaint(); }

private:
    juce::Point<float> centre() const { return { static_cast<float> (getWidth()) * 0.5f, radius + 40.0f }; }
    juce::String label;
    float radius;
};

/** Vertical slide switch with printed positions, for a choice parameter. */
class SlideSwitch final : public ParameterSlider
{
public:
    SlideSwitch (juce::RangedAudioParameter&, const juce::String& label, juce::StringArray positions, const juce::String& help);

    static constexpr int rowHeight = 30, headHeight = 34, slotX = 8;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void moveTo (int y);
    juce::String label;
    juce::StringArray positions;
    std::optional<ScopedDragNotification> drag;
    juce::Time lastWheel;
};

/** Hardware push button with its name printed below and, if it latches, an LED above. */
class PanelButton final : public juce::Button
{
public:
    PanelButton (const juce::String& name, juce::Colour, const juce::String& help);

    /** Makes it latch and follow a parameter. */
    void attach (juce::RangedAudioParameter&);
    void setLed (bool on);
    /** Lets a held button repeat, faster and faster. */
    void setRepeating() { setRepeatSpeed (400, 90, 12); }

    void paintButton (juce::Graphics&, bool over, bool down) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

private:
    juce::Colour colour;
    bool hasLed = false, ledOn = false;
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

/** Row of keys of which one is down. */
class KeyRow final : public juce::Component
{
public:
    enum class Look { choice, menu, momentary };
    struct Item { juce::String text, help; int width; Look look = Look::choice; };

    KeyRow (const juce::String& label, std::vector<Item>);

    std::function<void (int)> onChoose;
    void show (int index);
    void clear();                                   ///< no key down, for momentary keys
    void setItemText (const juce::String&);         ///< of the first key
    void setLabel (const juce::String&, bool warning = false);
    int getPreferredWidth() const;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int labelHeight = 24;

private:
    class Key;
    juce::String label;
    bool warning = false;
    std::vector<Item> items;
    juce::OwnedArray<juce::Button> keys;
};

/** A value in a small window: drag, wheel, arrow keys, or double-click to type. */
class ValueField final : public ParameterSlider
{
public:
    ValueField (juce::RangedAudioParameter&, const juce::String& label, const juce::String& help);

    /** Shows something other than the parameter, such as the host's tempo. */
    void setOverride (const juce::String& text);

    void paint (juce::Graphics&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { typeValue(); }

private:
    juce::String label, replacement;
};
