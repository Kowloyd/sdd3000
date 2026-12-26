#include "PresetManager.h"
#include "Parameters.h"
#include "RackDelayPresets.h"
#include <algorithm>
#include <cmath>

namespace
{
const juce::Identifier nameProperty ("presetName"), factoryProperty ("presetIsFactory");
constexpr auto initName = "Init";
constexpr auto fileFormat = "RackDelay preset";
constexpr int maxNameLength = 60;
constexpr juce::int64 maxFileSize = 256 * 1024;

float plainValue (const juce::RangedAudioParameter& p) { return p.convertFrom0to1 (p.getValue()); }
float legal (const juce::RangedAudioParameter& p, float plain) { return p.convertFrom0to1 (p.convertTo0to1 (juce::jlimit (p.getNormalisableRange().start, p.getNormalisableRange().end, plain))); }
juce::Result missing() { return juce::Result::fail ("That preset no longer exists."); }
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, juce::File userFolder)
    : state (s), folder (std::move (userFolder))
{
    const auto bank = juce::JSON::parse (juce::String::fromUTF8 (RackDelayPresets::factory_json, RackDelayPresets::factory_jsonSize));
    if (const auto* list = bank["presets"].getArray())
        for (const auto& item : *list)
        {
            Preset p;
            if (parse (item, p))
                presets.push_back (std::move (p));
        }
    numFactory = static_cast<int> (presets.size());
    jassert (numFactory == 50);
    refresh();
}

juce::File PresetManager::defaultUserFolder()
{
    const auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    return base.getChildFile ("Audio/Presets/" JucePlugin_Manufacturer "/" JucePlugin_Name);
   #else
    return base.getChildFile (JucePlugin_Manufacturer "/" JucePlugin_Name "/Presets");
   #endif
}

/** Everything that makes up a sound. Bypass, TAP and the tapped tempo belong to the session. */
std::vector<juce::RangedAudioParameter*> PresetManager::storedParameters() const
{
    std::vector<juce::RangedAudioParameter*> result;
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (const auto id = ranged->getParameterID(); id != params::hostBypassId && id != params::tapId && id != params::tapTempoId)
                result.push_back (ranged);
    return result;
}

std::map<juce::String, float> PresetManager::defaults() const
{
    std::map<juce::String, float> values;
    for (const auto* p : storedParameters())
        values[p->getParameterID()] = p->convertFrom0to1 (p->getDefaultValue());
    return values;
}

// ---- Files ---------------------------------------------------------------------

bool PresetManager::parse (const juce::var& data, Preset& preset) const
{
    const auto* values = data["values"].getDynamicObject();
    preset.name = data["name"].toString().trim().substring (0, maxNameLength);
    preset.category = data["category"].toString();
    preset.description = data["description"].toString();
    if (values == nullptr || preset.name.isEmpty())
        return false;

    // Controls that a file does not mention, such as ones added in later versions, get their defaults.
    preset.values = defaults();
    for (const auto* p : storedParameters())
    {
        const auto& value = values->getProperty (p->getParameterID());
        if (value.isVoid())
            continue;

        float plain = 0.0f;
        if (const auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (p))
        {
            const int index = choice->choices.indexOf (value.toString());
            if (index < 0)
                continue;
            plain = static_cast<float> (index);
        }
        else if (value.isBool())
            plain = static_cast<bool> (value) ? 1.0f : 0.0f;
        else if (value.isDouble() || value.isInt() || value.isInt64())
            plain = static_cast<float> (value);
        else
            continue;

        if (std::isfinite (plain))
            preset.values[p->getParameterID()] = legal (*p, plain);
    }
    return true;
}

juce::var PresetManager::toVar (const Preset& preset) const
{
    auto* values = new juce::DynamicObject();
    for (const auto* p : storedParameters())
    {
        const auto id = p->getParameterID();
        const float plain = preset.values.at (id);
        if (const auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (p))
            values->setProperty (id, choice->choices[juce::roundToInt (plain)]);
        else if (dynamic_cast<const juce::AudioParameterBool*> (p) != nullptr)
            values->setProperty (id, plain > 0.5f);
        else
            values->setProperty (id, std::round (static_cast<double> (plain) * 1000.0) / 1000.0);
    }

    auto* root = new juce::DynamicObject();
    root->setProperty ("format", fileFormat);
    root->setProperty ("version", 1);
    root->setProperty ("name", preset.name);
    root->setProperty ("category", preset.category);
    root->setProperty ("description", preset.description);
    root->setProperty ("values", juce::var (values));
    return juce::var (root);
}

juce::Result PresetManager::write (Preset& preset, const juce::File& target) const
{
    if (const auto made = target.getParentDirectory().createDirectory(); made.failed())
        return juce::Result::fail ("The preset folder could not be created: " + made.getErrorMessage());

    // Written to a temporary file first, so a failed save never destroys the old preset.
    if (! target.replaceWithText (juce::JSON::toString (toVar (preset)), false, false, "\n"))
        return juce::Result::fail ("The preset could not be written to " + target.getFullPathName());

    preset.file = target;
    return juce::Result::ok();
}

/** The real name is stored inside the file, so the file name only has to be legal everywhere. */
juce::File PresetManager::freeFileFor (const juce::String& name) const
{
    auto stem = juce::File::createLegalFileName (name).trim().trimCharactersAtEnd (". ");
    const juce::StringArray reserved { "con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8", "com9",
                                       "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9" };
    if (stem.isEmpty() || stem.startsWithChar ('.') || reserved.contains (stem.upToFirstOccurrenceOf (".", false, false), true))
        stem = "Preset " + stem;

    auto file = folder.getChildFile (stem + fileExtension);
    for (int n = 2; file.exists(); ++n)
        file = folder.getChildFile (stem + " " + juce::String (n) + fileExtension);
    return file;
}

void PresetManager::refresh()
{
    presets.resize (static_cast<size_t> (numFactory));
    for (const auto& entry : juce::RangedDirectoryIterator (folder, false, juce::String ("*") + fileExtension, juce::File::findFiles))
    {
        const auto file = entry.getFile();
        if (file.getSize() > maxFileSize)
            continue;

        Preset p;
        if (parse (juce::JSON::parse (file.loadFileAsString()), p) && findUserPreset (p.name) < 0)
        {
            p.file = file;
            presets.push_back (std::move (p));
        }
    }
    std::sort (presets.begin() + numFactory, presets.end(), [] (const Preset& a, const Preset& b) { return a.name.compareNatural (b.name) < 0; });
}

int PresetManager::findUserPreset (const juce::String& name) const
{
    for (size_t i = static_cast<size_t> (numFactory); i < presets.size(); ++i)
        if (presets[i].name.equalsIgnoreCase (name.trim()))
            return static_cast<int> (i);
    return -1;
}

// ---- Current preset --------------------------------------------------------------

juce::String PresetManager::getCurrentName() const { return state.state.getProperty (nameProperty, initName).toString(); }

int PresetManager::getCurrentIndex() const
{
    const auto name = getCurrentName();
    if (! static_cast<bool> (state.state.getProperty (factoryProperty, false)))
        return findUserPreset (name);

    for (int i = 0; i < numFactory; ++i)
        if (presets[static_cast<size_t> (i)].name == name)
            return i;
    return -1;
}

void PresetManager::setCurrent (const juce::String& name, bool factory)
{
    state.state.setProperty (nameProperty, name, nullptr);
    state.state.setProperty (factoryProperty, factory, nullptr);
    state.processor.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withProgramChanged (true));
}

bool PresetManager::isModified() const
{
    const int index = getCurrentIndex();
    if (index < 0 && getCurrentName() != initName)
        return false; // the preset is not on this computer, so there is nothing to compare with

    const auto reference = index < 0 ? defaults() : presets[static_cast<size_t> (index)].values;
    for (const auto* p : storedParameters())
        if (std::abs (p->convertTo0to1 (reference.at (p->getParameterID())) - p->getValue()) > 1.0e-4f)
            return true;
    return false;
}

void PresetManager::apply (const std::map<juce::String, float>& values)
{
    for (auto* p : storedParameters())
    {
        const float target = p->convertTo0to1 (values.at (p->getParameterID()));
        if (juce::exactlyEqual (target, p->getValue()))
            continue;
        p->beginChangeGesture();
        p->setValueNotifyingHost (target);
        p->endChangeGesture();
    }
}

void PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (presets.size())))
        return;
    const auto preset = presets[static_cast<size_t> (index)]; // a copy: hosts may call back into us
    apply (preset.values);
    setCurrent (preset.name, preset.isFactory());
}

void PresetManager::step (int direction)
{
    const int count = static_cast<int> (presets.size());
    const int current = getCurrentIndex();
    if (count > 0)
        load (current < 0 ? (direction > 0 ? 0 : count - 1) : (current + direction + count) % count);
}

void PresetManager::initialise()
{
    apply (defaults());
    setCurrent (initName, false);
}

// ---- Editing the user bank -----------------------------------------------------------

juce::Result PresetManager::saveAs (const juce::String& requestedName, bool replace)
{
    const auto name = requestedName.trim().substring (0, maxNameLength);
    if (name.isEmpty())
        return juce::Result::fail ("Enter a name for the preset.");

    refresh();
    Preset p;
    p.name = name;
    p.category = "User";
    if (const int existing = findUserPreset (name); existing >= 0)
    {
        if (! replace)
            return juce::Result::fail ("You already have a preset called " + name.quoted() + ".");
        p = presets[static_cast<size_t> (existing)];
        p.name = name;
    }
    for (const auto* parameter : storedParameters())
        p.values[parameter->getParameterID()] = legal (*parameter, plainValue (*parameter));

    if (const auto written = write (p, p.isFactory() ? freeFileFor (name) : p.file); written.failed())
        return written;
    refresh();
    setCurrent (name, false);
    return juce::Result::ok();
}

juce::Result PresetManager::save()
{
    const int index = getCurrentIndex();
    if (index < numFactory)
        return juce::Result::fail ("Factory presets cannot be changed. Use Save As.");
    return saveAs (getCurrentName(), true);
}

juce::Result PresetManager::rename (int index, const juce::String& requestedName)
{
    if (index < numFactory || index >= static_cast<int> (presets.size()))
        return index < numFactory ? juce::Result::fail ("Factory presets cannot be renamed.") : missing();

    const auto name = requestedName.trim().substring (0, maxNameLength);
    if (name.isEmpty())
        return juce::Result::fail ("Enter a name for the preset.");
    if (const int other = findUserPreset (name); other >= 0 && other != index)
        return juce::Result::fail ("You already have a preset called " + name.quoted() + ".");

    auto p = presets[static_cast<size_t> (index)];
    const auto oldFile = p.file;
    const bool wasCurrent = getCurrentIndex() == index;
    if (p.name == name)
        return juce::Result::ok();

    p.name = name;
    if (const auto written = write (p, freeFileFor (name)); written.failed())
        return written;
    oldFile.deleteFile(); // the new file holds the same sound
    refresh();
    if (wasCurrent)
        setCurrent (name, false);
    return juce::Result::ok();
}

juce::Result PresetManager::remove (int index)
{
    if (index < numFactory || index >= static_cast<int> (presets.size()))
        return index < numFactory ? juce::Result::fail ("Factory presets cannot be deleted.") : missing();

    const auto file = presets[static_cast<size_t> (index)].file;
    if (file.exists() && ! file.moveToTrash())
        return juce::Result::fail ("The preset could not be moved to the trash.");
    refresh();
    return juce::Result::ok();
}

juce::Result PresetManager::importFile (const juce::File& source)
{
    Preset p;
    if (source.getSize() > maxFileSize || ! parse (juce::JSON::parse (source.loadFileAsString()), p))
        return juce::Result::fail (source.getFileName().quoted() + " is not a RackDelay preset.");

    refresh();
    const auto original = p.name;
    for (int n = 2; findUserPreset (p.name) >= 0; ++n)
        p.name = original.substring (0, maxNameLength - 5) + " " + juce::String (n);

    if (const auto written = write (p, freeFileFor (p.name)); written.failed())
        return written;
    refresh();
    load (findUserPreset (p.name));
    return juce::Result::ok();
}
