#pragma once
#include "gui/FrontPanel.h"

/** The window: the front panel, scaled to fit, always in its own proportions. */
class RackDelayEditor final : public juce::AudioProcessorEditor
{
public:
    explicit RackDelayEditor (RackDelayProcessor&);

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0b0b0c)); }
    void resized() override;

private:
    /** One for all open windows. It is the default, so that menus and dialogs match too. */
    struct SharedLook
    {
        SharedLook() { juce::LookAndFeel::setDefaultLookAndFeel (&look); }
        ~SharedLook() { juce::LookAndFeel::setDefaultLookAndFeel (nullptr); }
        theme::LookAndFeel look;
    };
    juce::SharedResourcePointer<SharedLook> look;
    RackDelayProcessor& rack;
    FrontPanel panel;
    juce::TooltipWindow tooltips { this, 900 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackDelayEditor)
};
