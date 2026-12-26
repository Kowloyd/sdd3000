#pragma once
#include "TestHarness.h"
#include "PluginEditor.h"

/** The plug-in with an empty, temporary preset folder. */
struct Fixture
{
    Fixture() : folder (juce::File::createTempFile ("presets")), plugin (folder) {}
    ~Fixture() { folder.deleteRecursively(); }

    juce::RangedAudioParameter& p (const char* id)
    {
        for (auto* q : plugin.getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q); r != nullptr && r->getParameterID() == id) return *r;
        std::printf ("no parameter %s\n", id); std::abort();
    }
    float get (const char* id) { return p (id).convertFrom0to1 (p (id).getValue()); }
    void set (const char* id, float plain) { p (id).setValueNotifyingHost (p (id).convertTo0to1 (plain)); }
    juce::String text (const char* id) { return p (id).getCurrentValueAsText(); }
    int files() const { return folder.getNumberOfChildFiles (juce::File::findFiles); }

    juce::File folder;
    RackDelayProcessor plugin;
    PresetManager& presets = plugin.getPresets();
};
