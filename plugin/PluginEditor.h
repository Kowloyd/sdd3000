#pragma once
#include "PluginProcessor.h"
#include "PresetBar.h"

/** Preset bar over a plain list of every control. The designed panel replaces the list in Phase 8. */
class RackDelayEditor final : public juce::AudioProcessorEditor
{
public:
    explicit RackDelayEditor (RackDelayProcessor&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    static constexpr int barHeight = 40;
    PresetBar bar;
    juce::GenericAudioProcessorEditor controls;
    juce::TooltipWindow tooltips { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackDelayEditor)
};
