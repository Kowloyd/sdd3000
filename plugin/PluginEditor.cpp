#include "PluginEditor.h"

RackDelayEditor::RackDelayEditor (RackDelayProcessor& p)
    : AudioProcessorEditor (p), bar (p.getPresets()), controls (p)
{
    addAndMakeVisible (bar);
    addAndMakeVisible (controls);
    setResizable (true, true);
    setResizeLimits (420, 300, 1000, 1400);
    setSize (juce::jmax (480, controls.getWidth()), 640);
}

void RackDelayEditor::paint (juce::Graphics& g) { g.fillAll (getLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId)); }

void RackDelayEditor::resized()
{
    auto area = getLocalBounds();
    bar.setBounds (area.removeFromTop (barHeight));
    controls.setBounds (area);
}
