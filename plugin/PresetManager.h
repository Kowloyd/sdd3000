#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>
#include <vector>

/** One sound: parameter values by permanent ID, in plain units. Choices are kept as their text,
    so a preset file can be read, compared and carried between macOS, Windows and Linux.      */
struct Preset
{
    juce::String name, category, description;
    std::map<juce::String, float> values;   ///< plain values; a choice is its index
    juce::File file;                        ///< empty for factory presets

    bool isFactory() const { return file == juce::File(); }
};

/** The factory bank (inside the plug-in, so it cannot be damaged) and the user's own presets
    (one small JSON file each). Message thread only.                                        */
class PresetManager
{
public:
    static constexpr auto fileExtension = ".rackpreset";

    PresetManager (juce::AudioProcessorValueTreeState&, juce::File userFolder);

    /** The platform's usual place for this plug-in's presets. */
    static juce::File defaultUserFolder();
    juce::File getUserFolder() const { return folder; }

    /** Factory presets first, then the user's in alphabetical order. */
    const std::vector<Preset>& getPresets() const noexcept { return presets; }
    int getNumFactoryPresets() const noexcept { return numFactory; }

    /** -1 when the current sound has no preset in the lists. */
    int getCurrentIndex() const;
    juce::String getCurrentName() const;
    bool isModified() const;

    void load (int index);
    void step (int direction);              ///< +1 next, -1 previous, around the end
    void initialise();                      ///< factory reset: every control to its default. User presets stay

    /** `replace` allows overwriting a user preset of the same name. */
    juce::Result saveAs (const juce::String& name, bool replace);
    juce::Result save();                    ///< update the current user preset
    juce::Result rename (int index, const juce::String& newName);
    juce::Result remove (int index);        ///< to the system's trash
    juce::Result importFile (const juce::File&);

    int findUserPreset (const juce::String& name) const;
    void refresh();                         ///< re-read the user folder

private:
    std::vector<juce::RangedAudioParameter*> storedParameters() const;
    std::map<juce::String, float> defaults() const;
    void apply (const std::map<juce::String, float>&);
    void setCurrent (const juce::String& name, bool factory);

    bool parse (const juce::var&, Preset&) const;
    juce::var toVar (const Preset&) const;
    juce::Result write (Preset&, const juce::File&) const;
    juce::File freeFileFor (const juce::String& name) const;

    juce::AudioProcessorValueTreeState& state;
    juce::File folder;
    std::vector<Preset> presets;
    int numFactory = 0;
};
