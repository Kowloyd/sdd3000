#pragma once
#include "../PluginProcessor.h"
#include "Displays.h"
#include "PresetBar.h"

/** The complete rack front, drawn at a fixed logical size and scaled as a whole by the window. */
class FrontPanel final : public juce::Component,
                         private juce::Timer
{
public:
    static constexpr int width = 1720, height = 606;

    explicit FrontPanel (RackDelayProcessor&);
    ~FrontPanel() override { stopTimer(); }

    void resized() override;

private:
    /** Everything that never changes, kept as an image. */
    struct Backdrop final : public juce::Component
    {
        Backdrop() { setBufferedToImage (true); setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
    };

    struct RateLed final : public juce::Component
    {
        void set (bool shouldBeOn) { if (std::exchange (on, shouldBeOn) != shouldBeOn) repaint(); }
        void paint (juce::Graphics& g) override { theme::led (g, getLocalBounds().toFloat().getCentre(), 5.0f, on); }
        bool on = false;
    };

    void timerCallback() override;
    void refreshOptions();
    void upOrDown (int direction);
    void choose (const char* id, int index);
    int index (const char* id) const;
    int delayToShow() const;

    RackDelayProcessor& processor;
    PresetManager& presets;

    Backdrop backdrop;
    PresetBar presetBar;

    SlideSwitch inputAttenuator, lowFilter, highFilter, waveform, outputAttenuator;
    Knob inputLevel, feedback, intensity, frequency, balance;
    HeadroomMeter headroom;
    DigitalDisplay display;
    PanelButton write, program, down, up, feedbackInvert, hold, outputInvert, bypass;
    RateLed rateLed;

    KeyRow preamp, converter, outputMode, timeMode, note, tap;
    ValueField tempo, trim;

    bool programSelected = false;
    int slowTick = 0;
    double lastTime = 0.0;
};
