#include "PluginEditor.h"

RackDelayEditor::RackDelayEditor (RackDelayProcessor& p) : AudioProcessorEditor (p), rack (p), panel (p)
{
    int width = rack.getWindowWidth(); // before setResizeLimits, which resizes the window
    addAndMakeVisible (panel);

    constexpr double ratio = static_cast<double> (FrontPanel::width) / FrontPanel::height;
    setResizable (true, true);
    setResizeLimits (900, juce::roundToInt (900 / ratio), 3440, juce::roundToInt (3440 / ratio));
    getConstrainer()->setFixedAspectRatio (ratio);

    if (const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        width = juce::jmin (width, juce::roundToInt (screen->userBounds.getWidth() * 0.96));
    width = juce::jmax (900, width);
    setSize (width, juce::roundToInt (width / ratio));
}

void RackDelayEditor::resized()
{
    // The panel is laid out once at its logical size; the window only changes the scale.
    const float scale = juce::jmin (static_cast<float> (getWidth()) / FrontPanel::width, static_cast<float> (getHeight()) / FrontPanel::height);
    panel.setTransform (juce::AffineTransform::scale (scale).translated ((static_cast<float> (getWidth()) - FrontPanel::width * scale) * 0.5f,
                                                                         (static_cast<float> (getHeight()) - FrontPanel::height * scale) * 0.5f));
    rack.setWindowWidth (getWidth());
}
