#include "Controls.h"
#include <cmath>
#include <utility>

namespace
{
constexpr float pi = juce::MathConstants<float>::pi;
constexpr float sweep = 140.0f * pi / 180.0f; // each way from twelve o'clock

juce::Point<float> polar (juce::Point<float> c, float angle, float r) { return { c.x + std::sin (angle) * r, c.y - std::cos (angle) * r }; }
}

// ---- ParameterSlider ---------------------------------------------------------------

ParameterSlider::ParameterSlider (juce::RangedAudioParameter& p, const juce::String& help)
    : parameter (p), attachment (p, *this)
{
    setTextBoxStyle (NoTextBox, true, 0, 0);
    setName (p.getName (64));
    setTitle (p.getName (64));
    setTooltip (help);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false); // the space bar belongs to the host
    setDoubleClickReturnValue (true, p.convertFrom0to1 (p.getDefaultValue()), juce::ModifierKeys::altModifier);
    attachment.sendInitialUpdate();
}

void ParameterSlider::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        showMenu();
    else
        Slider::mouseDown (e);
}

void ParameterSlider::setOnce (float value)
{
    const ScopedDragNotification gesture (*this);
    setValue (value, juce::sendNotificationSync);
}

void ParameterSlider::showMenu()
{
    const juce::Component::SafePointer<ParameterSlider> safe (this);
    juce::PopupMenu menu;
    menu.addSectionHeader (parameter.getName (64) + ": " + parameter.getCurrentValueAsText() + (parameter.getLabel().isEmpty() ? "" : " " + parameter.getLabel()));
    if (! parameter.isDiscrete() || parameter.getNumSteps() > 16)
        menu.addItem ("Type a Value...", [safe] { if (safe != nullptr) safe->typeValue(); });
    menu.addItem ("Reset to Default", [safe]
    {
        if (safe != nullptr)
        {
            safe->setOnce (safe->parameter.convertFrom0to1 (safe->parameter.getDefaultValue()));
        }
    });

    // Hosts that offer it add their own entries here, such as automation and MIDI learn.
    if (auto* window = findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto* host = window->getHostContext())
            if (const auto context = host->getContextMenuForParameter (&parameter))
            {
                menu.addSeparator();
                for (juce::PopupMenu::MenuItemIterator it (context->getEquivalentPopupMenu()); it.next();)
                    menu.addItem (it.getItem());
            }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void ParameterSlider::typeValue()
{
    editor = std::make_unique<juce::TextEditor>();
    editor->setFont (theme::medium (18.0f));
    editor->setJustification (juce::Justification::centred);
    editor->setText (parameter.getCurrentValueAsText(), false);
    editor->setTitle (getTitle());
    getParentComponent()->addAndMakeVisible (*editor);
    editor->setBounds (juce::Rectangle<int> (92, 32).withCentre (getBounds().getCentre()));
    editor->selectAll();
    editor->grabKeyboardFocus();

    const juce::Component::SafePointer<ParameterSlider> safe (this);
    const auto close = [safe] (bool accept)
    {
        if (safe == nullptr || safe->editor == nullptr)
            return;
        std::shared_ptr<juce::TextEditor> old (std::move (safe->editor));
        const auto text = old->getText().replaceCharacter (',', '.').trim();
        if (accept && text.containsAnyOf ("0123456789"))
        {
            const auto& range = safe->parameter.getNormalisableRange();
            safe->setOnce (juce::jlimit (range.start, range.end, text.getFloatValue()));
        }
        juce::MessageManager::callAsync ([old] {}); // it is still on the call stack
    };
    editor->onReturnKey = [close] { close (true); };
    editor->onEscapeKey = [close] { close (false); };
    editor->onFocusLost = [close] { close (true); };
}

// ---- Knob ------------------------------------------------------------------------------

Knob::Knob (juce::RangedAudioParameter& p, const juce::String& l, float r, const juce::String& help)
    : ParameterSlider (p, help), label (l), radius (r)
{
    setSliderStyle (RotaryVerticalDrag);
    setMouseDragSensitivity (220);
    setVelocityModeParameters (0.5, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
}

void Knob::centreAt (int x, int y)
{
    const int width = juce::roundToInt (radius * 2.0f) + 60;
    setBounds (x - width / 2, y - juce::roundToInt (radius) - 40, width, juce::roundToInt (radius * 2.0f) + 98);
}

bool Knob::hitTest (int x, int y) { return centre().getDistanceFrom ({ static_cast<float> (x), static_cast<float> (y) }) < radius + 8.0f; }

void Knob::paint (juce::Graphics& g)
{
    const auto c = centre();
    for (int i = 0; i <= 10; ++i)
    {
        const float a = sweep * (static_cast<float> (i) - 5.0f) / 5.0f;
        g.setColour (theme::dim);
        g.drawLine ({ polar (c, a, radius + 7.0f), polar (c, a, radius + 13.0f) }, i % 5 == 0 ? 2.2f : 1.3f);
        if (i % 5 == 0)
        {
            g.setFont (theme::medium (15.0f));
            g.drawText (juce::String (i), juce::Rectangle<float> (26.0f, 18.0f).withCentre (polar (c, a, radius + 25.0f)), juce::Justification::centred);
        }
    }

    const auto disc = [] (juce::Point<float> at, float r) { return juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (at); };
    const auto shadow = c.translated (5.0f, 10.0f);
    juce::ColourGradient dark (juce::Colours::black.withAlpha (0.75f), shadow, juce::Colours::transparentBlack, shadow.translated (radius * 1.3f, 0.0f), true);
    dark.addColour (0.68, juce::Colours::black.withAlpha (0.6f));
    g.setGradientFill (dark);
    g.fillEllipse (disc (shadow, radius * 1.3f));

    juce::Path skirt;
    for (int k = 0; k < 72; ++k)
    {
        const auto p = polar (c, static_cast<float> (k) * pi / 36.0f, k % 2 == 0 ? radius - 2.0f : radius);
        k == 0 ? skirt.startNewSubPath (p) : skirt.lineTo (p);
    }
    skirt.closeSubPath();
    juce::ColourGradient metal (juce::Colour (0xff5b5c60), c.translated (-radius, -radius), juce::Colour (0xff0c0c0d), c.translated (radius, radius), false);
    metal.addColour (0.5, juce::Colour (0xff1b1b1d));
    g.setGradientFill (metal);
    g.fillPath (skirt);

    const float cap = radius * 0.7f;
    g.setColour (juce::Colour (0xffd9d2c2).brighter (isMouseOverOrDragging() ? 0.25f : 0.0f));
    g.fillEllipse (disc (c, cap));
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.45f), c.translated (-cap, -cap), juce::Colours::black.withAlpha (0.3f), c.translated (cap * 0.7f, cap), false);
    sheen.addColour (0.5, juce::Colours::transparentWhite);
    g.setGradientFill (sheen);
    g.fillEllipse (disc (c, cap));

    const float angle = sweep * (static_cast<float> (valueToProportionOfLength (getValue())) * 2.0f - 1.0f);
    juce::Path pointer;
    pointer.startNewSubPath (polar (c, angle, radius * 0.22f));
    pointer.lineTo (polar (c, angle, radius - 3.0f));
    g.setColour (theme::accent);
    g.strokePath (pointer, juce::PathStrokeType (4.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (hasKeyboardFocus (true))
    {
        g.setColour (theme::accent);
        g.drawEllipse (disc (c, radius + 4.0f), 1.6f);
    }

    const bool showValue = isMouseOverOrDragging() || hasKeyboardFocus (true);
    g.setColour (showValue ? theme::accent.brighter (0.25f) : theme::ink);
    g.setFont (theme::bold (17.0f));
    g.drawText (showValue ? parameter.getCurrentValueAsText() : label, getLocalBounds().removeFromBottom (26), juce::Justification::centred);
}

// ---- SlideSwitch ---------------------------------------------------------------------------

SlideSwitch::SlideSwitch (juce::RangedAudioParameter& p, const juce::String& l, juce::StringArray names, const juce::String& help)
    : ParameterSlider (p, help), label (l), positions (std::move (names))
{
    setSliderStyle (LinearVertical);
    setSize (label.length() > 8 ? 84 : 74, headHeight + rowHeight * positions.size() + 4);
}

void SlideSwitch::moveTo (int y)
{
    const int row = juce::jlimit (0, positions.size() - 1, (y - headHeight) / rowHeight);
    setValue (row, juce::sendNotificationSync);
}

void SlideSwitch::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return ParameterSlider::mouseDown (e);
    drag.emplace (*this);
    moveTo (e.y);
}

void SlideSwitch::mouseDrag (const juce::MouseEvent& e) { if (drag) moveTo (e.y); }
void SlideSwitch::mouseUp (const juce::MouseEvent&) { drag.reset(); }

// The first position is at the top, so "up" means a lower number.
void SlideSwitch::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.eventTime == lastWheel || std::abs (wheel.deltaY) < 0.01f || wheel.isInertial)
        return;
    lastWheel = e.eventTime;
    setOnce (juce::jlimit (0.0f, static_cast<float> (positions.size() - 1), static_cast<float> (getValue()) + ((wheel.deltaY > 0.0f) != wheel.isReversed ? -1.0f : 1.0f)));
}

bool SlideSwitch::keyPressed (const juce::KeyPress& key)
{
    const int step = key == juce::KeyPress::upKey ? -1 : (key == juce::KeyPress::downKey ? 1 : 0);
    if (step != 0)
        setOnce (juce::jlimit (0.0f, static_cast<float> (positions.size() - 1), static_cast<float> (getValue()) + static_cast<float> (step)));
    return step != 0;
}

void SlideSwitch::paint (juce::Graphics& g)
{
    const int selected = juce::roundToInt (getValue());
    g.setFont (theme::bold (17.0f));
    g.setColour (theme::ink);
    g.drawText (label, 0, 0, getWidth(), 24, juce::Justification::left);

    const juce::Rectangle<float> slot (static_cast<float> (slotX), static_cast<float> (headHeight), 20.0f, static_cast<float> (rowHeight * positions.size()));
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (slot, 3.0f);
    g.setColour (juce::Colour (0xff55524c));
    g.drawVerticalLine (juce::roundToInt (slot.getRight()), slot.getY() + 2.0f, slot.getBottom() - 2.0f);

    for (int i = 0; i < positions.size(); ++i)
    {
        const bool on = i == selected;
        const juce::Rectangle<float> row (slot.getRight() + 11.0f, slot.getY() + static_cast<float> (i * rowHeight), static_cast<float> (getWidth()) - slot.getRight() - 11.0f, static_cast<float> (rowHeight));
        g.setColour (on ? theme::ink : theme::dim);

        // Triangle and square are printed as their shapes.
        const float x = row.getX(), y = row.getCentreY();
        juce::Path wave;
        if (positions[i] == "/\\")      { wave.startNewSubPath (x, y + 6.0f); wave.lineTo (x + 10.0f, y - 7.0f); wave.lineTo (x + 20.0f, y + 6.0f); }
        else if (positions[i] == "[]")  { wave.startNewSubPath (x, y + 6.0f); for (auto p : { juce::Point<float> (0, -6), { 10, -6 }, { 10, 6 }, { 20, 6 }, { 20, -6 } }) wave.lineTo (x + p.x, y + p.y); }
        else
        {
            g.setFont (on ? theme::bold (16.0f) : theme::medium (16.0f));
            g.drawText (positions[i], row, juce::Justification::centredLeft);
        }
        g.strokePath (wave, juce::PathStrokeType (2.3f));
    }

    const auto handle = juce::Rectangle<float> (26.0f, 25.0f).withCentre ({ slot.getCentreX(), slot.getY() + (static_cast<float> (selected) + 0.5f) * static_cast<float> (rowHeight) });
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff77777a), handle.getTopLeft(), juce::Colour (0xff2c2c2e), handle.getBottomLeft(), false));
    g.fillRoundedRectangle (handle, 2.0f);
    g.setColour (theme::accent);
    g.fillRect (handle.withSizeKeepingCentre (20.0f, 3.2f));
    if (hasKeyboardFocus (true))
        theme::focusRing (g, getLocalBounds().toFloat().withTrimmedTop (static_cast<float> (headHeight) - 6.0f));
}

// ---- PanelButton -----------------------------------------------------------------------------

PanelButton::PanelButton (const juce::String& name, juce::Colour c, const juce::String& help) : Button (name), colour (c)
{
    setTooltip (help);
    setTitle (name);
    setMouseClickGrabsKeyboardFocus (false);
}

void PanelButton::attach (juce::RangedAudioParameter& p)
{
    hasLed = true;
    setClickingTogglesState (true);
    setTitle (p.getName (64));
    attachment = std::make_unique<juce::ButtonParameterAttachment> (p, *this);
}

void PanelButton::setLed (bool on)
{
    hasLed = true;
    if (std::exchange (ledOn, on) != on)
        repaint();
}

void PanelButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto area = getLocalBounds();
    const auto top = area.removeFromTop (22), text = area.removeFromBottom (26);
    if (hasLed)
        theme::led (g, top.toFloat().getCentre().translated (0.0f, -1.0f), 5.0f, attachment != nullptr ? getToggleState() : ledOn);
    const auto face = area.toFloat().reduced (6.0f, 0.0f).withTrimmedBottom (6.0f);
    theme::key (g, face, colour, down, over);
    if (hasKeyboardFocus (true))
        theme::focusRing (g, face.expanded (4.0f));
    g.setColour (theme::ink);
    g.setFont (theme::bold (17.0f));
    g.drawText (getName(), text, juce::Justification::centred);
}

// ---- KeyRow ------------------------------------------------------------------------------------

class KeyRow::Key final : public juce::Button
{
public:
    explicit Key (const Item& item) : Button (item.text), look (item.look)
    {
        setTooltip (item.help);
        setTitle (item.text);
        setRadioGroupId (1);
        setMouseClickGrabsKeyboardFocus (false);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto area = getLocalBounds().toFloat().reduced (1.5f, 0.0f);
        const bool on = getToggleState();
        const auto fill = look == Look::momentary ? theme::accent : (on ? theme::panel : theme::stripKey);
        g.setColour (down ? fill.darker (0.15f) : (over ? fill.brighter (0.15f) : fill));
        g.fillRoundedRectangle (area, 3.0f);
        g.setColour (on ? juce::Colours::white : theme::stripInk);
        g.setFont (on ? theme::bold (16.0f) : theme::medium (16.0f));
        g.drawText (getName(), getLocalBounds().withTrimmedRight (look == Look::menu ? 18 : 0), juce::Justification::centred);
        if (look == Look::menu)
        {
            const juce::Point<float> tip (area.getRight() - 16.0f, area.getCentreY() + 4.0f);
            juce::Path arrow;
            arrow.startNewSubPath (tip.translated (-6.0f, -6.0f));
            arrow.lineTo (tip);
            arrow.lineTo (tip.translated (6.0f, -6.0f));
            g.strokePath (arrow, juce::PathStrokeType (2.0f));
        }
        if (hasKeyboardFocus (true))
            theme::focusRing (g, area);
    }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

private:
    Look look;
};

KeyRow::KeyRow (const juce::String& l, std::vector<Item> list) : label (l), items (std::move (list))
{
    setTitle (label);
    for (int i = 0; i < static_cast<int> (items.size()); ++i)
    {
        auto* k = keys.add (new Key (items[static_cast<size_t> (i)]));
        k->onClick = [this, i] { if (onChoose) onChoose (i); };
        addAndMakeVisible (k);
    }
    setSize (getPreferredWidth(), labelHeight + 44);
}

int KeyRow::getPreferredWidth() const
{
    int w = 0;
    for (const auto& i : items) w += i.width;
    return w;
}

void KeyRow::show (int index)
{
    if (auto* k = keys[index])
        k->setToggleState (true, juce::dontSendNotification);
}

void KeyRow::clear()
{
    for (auto* k : keys)
        k->setToggleState (false, juce::dontSendNotification);
}

void KeyRow::setItemText (const juce::String& text)
{
    if (keys[0]->getName() == text)
        return;
    keys[0]->setName (text);
    keys[0]->setTitle (label + ": " + text);
    keys[0]->repaint();
}

void KeyRow::setLabel (const juce::String& text, bool warn)
{
    if (text == label && warn == warning)
        return;
    label = text;
    warning = warn;
    repaint();
}

void KeyRow::paint (juce::Graphics& g)
{
    g.setColour (warning ? juce::Colour (0xffa83a10) : theme::stripDim);
    g.setFont (theme::bold (15.0f));
    g.drawText (label, 2, 0, getWidth(), 20, juce::Justification::left);
}

void KeyRow::resized()
{
    auto area = getLocalBounds().withTrimmedTop (labelHeight);
    for (int i = 0; i < keys.size(); ++i)
        keys[i]->setBounds (area.removeFromLeft (items[static_cast<size_t> (i)].width));
}

// ---- ValueField ------------------------------------------------------------------------------------

ValueField::ValueField (juce::RangedAudioParameter& p, const juce::String& l, const juce::String& help) : ParameterSlider (p, help), label (l)
{
    setSliderStyle (RotaryVerticalDrag);
    setMouseDragSensitivity (300);
    setVelocityModeParameters (0.5, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
}

void ValueField::setOverride (const juce::String& text)
{
    if (std::exchange (replacement, text) != text)
        repaint();
}

void ValueField::paint (juce::Graphics& g)
{
    g.setColour (theme::stripDim);
    g.setFont (theme::bold (15.0f));
    g.drawText (label, 2, 0, getWidth(), 20, juce::Justification::left);
    const auto box = getLocalBounds().withTrimmedTop (KeyRow::labelHeight).toFloat().reduced (1.5f, 0.0f);
    g.setColour (isMouseOverOrDragging() ? theme::panel.brighter (0.1f) : theme::panel);
    g.fillRoundedRectangle (box, 3.0f);
    g.setColour (replacement.isEmpty() ? juce::Colours::white : theme::dim);
    g.setFont (theme::medium (16.0f));
    const auto unit = parameter.getLabel();
    g.drawText (replacement.isEmpty() ? parameter.getCurrentValueAsText().upToFirstOccurrenceOf (" ", false, false) + (unit == "dB" ? " dB" : "") : replacement, box, juce::Justification::centred);
    if (hasKeyboardFocus (true))
        theme::focusRing (g, box);
}
