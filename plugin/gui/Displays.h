#pragma once
#include "Controls.h"

/** Red seven-segment window: program number and delay time. Drag or scroll the time to change
    it, double-click to type it.                                                             */
class DigitalDisplay final : public ParameterSlider
{
public:
    DigitalDisplay (juce::RangedAudioParameter& delayTime, const juce::String& help);

    /** `program` is 1-99, or 0 for none. `edited` lights the dot behind it.
        A negative time shows as dashes. */
    void show (int program, bool edited, int milliseconds);

    void showTime (int newMilliseconds) { show (program, edited, newMilliseconds); }

    /** While synced, the time comes from the tempo and cannot be dragged. */
    void setEditable (bool);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { if (editable || e.mods.isPopupMenu()) ParameterSlider::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override { if (editable) Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (editable) Slider::mouseUp (e); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (editable) Slider::mouseWheelMove (e, w); }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (editable) typeValue(); }

private:
    static void digit (juce::Graphics&, float x, float y, int value);
    int program = -1, milliseconds = -2;
    bool edited = false, editable = true;
};

/** Six-LED HEADROOM meter. */
class HeadroomMeter final : public juce::Component,
                            public juce::SettableTooltipClient
{
public:
    HeadroomMeter();

    /** Peak since the last call, and the time that has passed. */
    void update (float decibels, float seconds);
    void paint (juce::Graphics&) override;

private:
    static constexpr float steps[] { 3.0f, 0.0f, -5.0f, -10.0f, -15.0f, -20.0f };
    int litCount() const;
    float level = -100.0f;
    int lit = 0;
};
