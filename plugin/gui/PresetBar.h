#pragma once
#include "../PresetManager.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

/** Previous / name / next / Save, with everything else in the name's menu. */
class PresetBar final : public juce::Component,
                        private juce::Timer
{
public:
    explicit PresetBar (PresetManager&);

    void resized() override;

    /** Updates the user's own preset, or asks for a name. */
    void save();

private:
    void timerCallback() override { showCurrent(); }
    void showCurrent();
    void showMenu();
    void askForName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)>);
    void saveUnder (const juce::String& name);
    void confirm (const juce::String& title, const juce::String& text, const juce::String& action, std::function<void()>);
    void report (const juce::Result&);
    void chooseImport();

    PresetManager& presets;
    juce::TextButton previous { "<" }, name, next { ">" }, saveButton { "Save" };
    std::unique_ptr<juce::AlertWindow> dialog;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};
