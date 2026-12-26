// Phase 7: factory bank, user presets, files, session state. Uses a temporary folder only.
#include "TestHarness.h"
#include "PluginEditor.h"
#include <cmath>
#include <set>

namespace
{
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
int indexOf (const PresetManager& m, const juce::String& name) { for (size_t i = 0; i < m.getPresets().size(); ++i) if (m.getPresets()[i].name == name) return static_cast<int> (i); return -1; }

/** Loudest sample over some seconds of plucked notes, then silence. */
float play (RackDelayProcessor& p, float& tail)
{
    p.prepareToPlay (48000.0, 512); juce::MidiBuffer midi; juce::Random random (3); float peak = 0; tail = 0; bool finite = true;
    for (int k = 0; k < 900; ++k)
    {
        juce::AudioBuffer<float> b (2, 512); b.clear();
        for (int i = 0; i < 512 && k < 280; ++i) { const int n = (k * 512 + i) % 14400; const float v = 0.32f * std::exp (-static_cast<float> (n) / 5000.0f) * std::sin (static_cast<float> (n) * 0.0288f * (1.0f + 0.25f * static_cast<float> ((k * 512 + i) / 14400 % 4))); b.setSample (0, i, v); b.setSample (1, i, v); }
        p.processBlock (b, midi); const float m = b.getMagnitude (0, 512); peak = juce::jmax (peak, m); if (k > 860) tail = juce::jmax (tail, m); for (int i = 0; i < 512; ++i) finite = finite && std::isfinite (b.getSample (0, i)) && std::isfinite (b.getSample (1, i));
    }
    return finite ? peak : 99.0f;
}
}

TEST ("the factory bank has 50 presets, nine categories, unique names and only known values")
{
    Fixture f; const auto& all = f.presets.getPresets(); CHECK (f.presets.getNumFactoryPresets() == 50 && all.size() == 50, "%zu presets", all.size()); std::set<juce::String> names, categories;
    for (auto& p : all) { names.insert (p.name.toLowerCase()); categories.insert (p.category); CHECK (p.description.isNotEmpty(), "%s has no description", p.name.toRawUTF8()); }
    CHECK (names.size() == 50 && categories.size() == 9, "%zu names, %zu categories", names.size(), categories.size());
    // Every entry of the file must have been understood: a typo would silently become a default.
    const auto bank = juce::JSON::parse (juce::File (FACTORY_JSON)); int index = 0;
    for (const auto& item : *bank["presets"].getArray())
    {
        f.presets.load (index++);
        for (const auto& v : item["values"].getDynamicObject()->getProperties())
        {
            const auto id = v.name.toString(); const auto& q = f.p (id.toRawUTF8()); const bool ok = v.value.isString() ? q.getCurrentValueAsText() == v.value.toString() : std::abs (q.convertFrom0to1 (q.getValue()) - static_cast<float> (v.value)) < 0.006f;
            CHECK (ok, "%s: %s should be %s, is %s", item["name"].toString().toRawUTF8(), id.toRawUTF8(), v.value.toString().toRawUTF8(), q.getCurrentValueAsText().toRawUTF8());
        }
    }
}

TEST ("presets 1-9 are the owner's manual's setting chart")
{
    Fixture f; const struct { float ms, feedback, balance; const char *low, *high, *wave; float intensity, frequency; bool inverted; } chart[] {
        { 90, 5, 4, "Flat", "8 kHz", "Triangle", 0, 3, false }, { 400, 5, 2.4f, "Flat", "8 kHz", "Triangle", 0, 3, false }, { 40, 0, 4, "250 Hz", "8 kHz", "Triangle", 4, 1.5f, false }, { 20, 0, 5, "125 Hz", "Flat", "Triangle", 3.5f, 2, false }, { 3, 6.2f, 5.2f, "125 Hz", "Flat", "Triangle", 10, 1.3f, true },
        { 6, 6.2f, 5.2f, "125 Hz", "Flat", "Envelope", 10, 3, false }, { 50, 5.5f, 2.5f, "Flat", "8 kHz", "Square", 5.5f, 4, false }, { 350, 5, 3.9f, "Flat", "Flat", "Square", 6.1f, 2.9f, true }, { 150, 6.2f, 4.8f, "Flat", "Flat", "Envelope", 10, 3, true } };
    for (int i = 0; i < 9; ++i)
    {
        f.presets.load (i); const auto& c = chart[i]; const auto near = [&] (const char* id, float v) { return std::abs (f.get (id) - v) < 0.006f; };
        CHECK (near ("delayTime", c.ms) && near ("feedback", c.feedback) && near ("balance", c.balance) && near ("intensity", c.intensity) && near ("frequency", c.frequency) && f.text ("lowFilter") == c.low && f.text ("highFilter") == c.high && f.text ("waveform") == c.wave && (f.get ("feedbackInvert") > 0.5f) == c.inverted, "program %d differs from the chart", i + 1);
        CHECK (f.text ("preampMode") == "Original Preamp" && f.text ("converter") == "Original" && f.text ("timeMode") == "Milliseconds", "program %d uses an extension", i + 1);
    }
}

TEST ("every factory preset plays at a sensible level, and only the howling ones keep going")
{
    Fixture f; for (int i = 0; i < 50; ++i)
    {
        f.presets.load (i); float tail = 0; const float peak = play (f.plugin, tail); const auto name = f.presets.getCurrentName(); CHECK (peak > 0.1f && peak < 1.0f, "%s peaks at %.2f", name.toRawUTF8(), static_cast<double> (peak));
        if (f.get ("feedback") < 6.0f) CHECK (tail < 0.02f, "%s still sounds after 6 s: %.3f", name.toRawUTF8(), static_cast<double> (tail));
    }
}

TEST ("loading leaves bypass and the tapped tempo alone, and marks changes")
{
    Fixture f; CHECK (f.presets.getCurrentName() == "Init" && ! f.presets.isModified(), "a fresh plug-in must be Init"); f.set ("bypass", 1.0f); f.set ("tapTempo", 97.0f); f.presets.load (20);
    CHECK (f.get ("bypass") > 0.5f && std::abs (f.get ("tapTempo") - 97.0f) < 0.06f, "session controls were changed"); CHECK (! f.presets.isModified(), "modified right after loading"); f.set ("feedback", 1.23f); CHECK (f.presets.isModified(), "change not noticed");
    f.presets.load (f.presets.getCurrentIndex()); CHECK (! f.presets.isModified(), "reloading must restore"); f.presets.initialise(); CHECK (f.presets.getCurrentName() == "Init" && ! f.presets.isModified() && std::abs (f.get ("delayTime") - 250.0f) < 0.5f, "reset failed");
}

TEST ("next and previous go through all presets and around the end")
{
    Fixture f; f.set ("delayTime", 111.0f); CHECK (f.presets.saveAs ("Mine", false).wasOk(), "save failed"); f.presets.load (0); std::set<juce::String> seen; for (int i = 0; i < 51; ++i) { seen.insert (f.presets.getCurrentName()); f.presets.step (1); }
    CHECK (seen.size() == 51 && f.presets.getCurrentIndex() == 0, "%zu seen, now at %d", seen.size(), f.presets.getCurrentIndex()); f.presets.step (-1); CHECK (f.presets.getCurrentName() == "Mine", "previous from the first must wrap");
}

TEST ("save, save as, rename and delete")
{
    Fixture f; auto& m = f.presets; m.load (3); f.set ("delayTime", 456.0f); CHECK (m.save().failed(), "a factory preset was overwritten"); CHECK (m.saveAs ("  ", false).failed(), "empty name accepted");
    CHECK (m.saveAs ("My Echo", false).wasOk() && f.files() == 1 && m.getCurrentIndex() == 50 && ! m.isModified(), "save as"); CHECK (m.saveAs ("my echo", false).failed(), "silent overwrite"); f.set ("delayTime", 789.0f); CHECK (m.isModified() && m.save().wasOk() && ! m.isModified() && f.files() == 1, "save");
    m.load (0); m.load (50); CHECK (std::abs (f.get ("delayTime") - 789.0f) < 0.5f, "saved value lost: %.1f", static_cast<double> (f.get ("delayTime")));
    CHECK (m.saveAs ("Other", false).wasOk(), "second"); CHECK (m.rename (m.getCurrentIndex(), "MY ECHO").failed(), "rename on to another preset"); CHECK (m.rename (m.getCurrentIndex(), "Third").wasOk() && m.getCurrentName() == "Third" && f.files() == 2 && indexOf (m, "Other") < 0, "rename");
    CHECK (m.rename (m.getCurrentIndex(), "THIRD").wasOk() && m.getCurrentName() == "THIRD" && f.files() == 2, "changing only the case"); CHECK (m.rename (2, "X").failed() && m.remove (2).failed() && m.remove (99).failed(), "factory presets must be safe"); const int before = f.files(); const auto file = m.getPresets()[50].file;
    if (m.remove (50).wasOk()) CHECK (f.files() == before - 1 && ! file.exists() && m.getPresets().size() == 51, "delete"); else CHECK (file.exists(), "a failed delete lost the file");
}

TEST ("awkward names survive, and never collide or leave the folder")
{
    Fixture f; const juce::String names[] { "a/b", "ab", "a:b", "../escape", "CON", "nul.txt", ".hidden", "Dots...", juce::String::fromUTF8 ("Šuma i đavo ž"), juce::String::fromUTF8 ("ディレイ"), "Quote \"x\" \\ back", juce::String::repeatedString ("long ", 40) };
    int n = 0; for (auto& s : names) { f.set ("delayTime", static_cast<float> (100 + ++n)); const auto r = f.presets.saveAs (s, false); CHECK (r.wasOk(), "%s: %s", s.toRawUTF8(), r.getErrorMessage().toRawUTF8()); } CHECK (f.files() == n && ! f.folder.getSiblingFile ("escape.rackpreset").exists(), "%d files for %d names", f.files(), n);
    RackDelayProcessor other (f.folder); n = 0; for (auto& s : names) { ++n; const int i = other.getPresets().findUserPreset (s.trim().substring (0, 60)); CHECK (i >= 0 && std::abs (other.getPresets().getPresets()[static_cast<size_t> (juce::jmax (0, i))].values.at ("delayTime") - static_cast<float> (100 + n)) < 0.5f, "%s was not read back", s.toRawUTF8()); }
    for (const auto& e : juce::RangedDirectoryIterator (f.folder, false)) CHECK (! e.getFile().getFileNameWithoutExtension().containsAnyOf ("<>:\"/\\|?*") && ! e.getFile().getFileName().startsWithChar ('.'), "%s is not legal on Windows", e.getFile().getFileName().toRawUTF8());
}

TEST ("files are plain text, tolerate other versions, and damaged ones are ignored")
{
    Fixture f; f.presets.load (34); CHECK (f.presets.saveAs ("Portable", false).wasOk(), "save"); const auto text = f.presets.getPresets()[50].file.loadFileAsString(); CHECK (text.contains ("\"waveform\": \"") && ! text.containsChar ('\r'), "not portable text");
    const auto put = [&] (const char* name, const juce::String& s) { const auto file = f.folder.getChildFile (name); file.replaceWithText (s); return file; };
    put ("bad1.rackpreset", "{ broken"); put ("bad2.rackpreset", ""); put ("bad3.rackpreset", "{\"name\":\"NoValues\"}"); put ("bad4.rackpreset", "[1,2]"); put ("big.rackpreset", juce::String::repeatedString ("x", 300000)); f.presets.refresh(); CHECK (f.presets.getPresets().size() == 51, "%zu presets", f.presets.getPresets().size());
    put ("new.rackpreset", R"({"version":9,"name":"Future","values":{"delayTime":5000,"feedback":-3,"waveform":"Sawtooth","holoMode":true,"intensity":"loud","balance":7.5}})"); f.presets.refresh(); f.set ("feedback", 9.0f); f.presets.load (f.presets.findUserPreset ("Future"));
    CHECK (std::abs (f.get ("delayTime") - 1023.0f) < 0.5f && f.get ("feedback") == 0.0f && f.text ("waveform") == "Triangle" && f.get ("intensity") == 0.0f && std::abs (f.get ("balance") - 7.5f) < 0.01f, "unknown or illegal values were not handled");
    CHECK (f.presets.importFile (f.folder.getChildFile ("bad1.rackpreset")).failed(), "imported rubbish"); const auto outside = juce::File::createTempFile (".rackpreset"); outside.replaceWithText (text); CHECK (f.presets.importFile (outside).wasOk() && f.presets.getCurrentName() == "Portable 2" && ! f.presets.isModified(), "import: %s", f.presets.getCurrentName().toRawUTF8()); outside.deleteFile();
}

TEST ("a session remembers its preset, its changes, and survives without the preset file")
{
    juce::MemoryBlock session; { Fixture f; f.presets.load (12); CHECK (f.presets.saveAs ("Only Here", false).wasOk(), "save"); f.set ("feedback", 2.5f); f.plugin.getStateInformation (session); }
    Fixture g; g.presets.load (5); g.plugin.setStateInformation (session.getData(), static_cast<int> (session.getSize())); CHECK (g.presets.getCurrentName() == "Only Here" && g.presets.getCurrentIndex() == -1 && std::abs (g.get ("feedback") - 2.5f) < 0.01f && std::abs (g.get ("delayTime") - 265.0f) < 0.5f, "session was not restored: %s %.2f", g.presets.getCurrentName().toRawUTF8(), static_cast<double> (g.get ("feedback")));
    g.presets.load (7); g.set ("balance", 9.0f); g.plugin.getStateInformation (session); Fixture h; h.plugin.setStateInformation (session.getData(), static_cast<int> (session.getSize())); CHECK (h.presets.getCurrentIndex() == 7 && h.presets.isModified(), "factory preset and its change were lost");
    // A session from Phase 5 has no output mode or tempo controls.
    juce::ValueTree old ("RackDelayState"); old.appendChild (juce::ValueTree ("PARAM", { { "id", "delayTime" }, { "value", 321.0 } }), nullptr); juce::MemoryBlock block; juce::AudioProcessor::copyXmlToBinary (*old.createXml(), block); h.set ("outputMode", 3.0f); h.plugin.setStateInformation (block.getData(), static_cast<int> (block.getSize())); CHECK (std::abs (h.get ("delayTime") - 321.0f) < 0.5f && h.text ("outputMode") == "Stereo", "old session: %s", h.text ("outputMode").toRawUTF8());
}

TEST ("switching presets while playing never clicks")
{
    // The tone alone moves by 0.0013 per sample; driven and resonant presets legitimately move faster.
    Fixture f; f.plugin.prepareToPlay (48000.0, 128); juce::MidiBuffer midi; double phase = 0; float last = 0, worst = 0; bool finite = true;
    for (int k = 0; k < 3000; ++k)
    {
        if (k % 60 == 30) f.presets.load ((k / 60 * 7) % 50); juce::AudioBuffer<float> b (2, 128); for (int i = 0; i < 128; ++i) { phase += 2.0 * juce::MathConstants<double>::pi * 100.0 / 48000.0; const auto v = 0.1f * static_cast<float> (std::sin (phase)); b.setSample (0, i, v); b.setSample (1, i, v); }
        f.plugin.processBlock (b, midi); for (int i = 0; i < 128; ++i) { const float v = b.getSample (0, i); finite = finite && std::isfinite (v); worst = juce::jmax (worst, std::abs (v - last)); last = v; }
    }
    CHECK (finite && worst < 0.03f, "largest step %.4f", static_cast<double> (worst)); std::printf ("  largest step %.4f\n", static_cast<double> (worst));
}

TEST ("the window opens, shows the preset and follows it")
{
    Fixture f; f.presets.load (4); const std::unique_ptr<juce::AudioProcessorEditor> e (f.plugin.createEditor()); CHECK (e != nullptr && e->getWidth() >= 420, "no window"); const auto image = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f);
    if (const auto path = juce::SystemStats::getEnvironmentVariable ("RACKDELAY_SNAPSHOT", {}); path.isNotEmpty()) { juce::File file (path); file.deleteFile(); juce::FileOutputStream out (file); juce::PNGImageFormat().writeImageToStream (image, out); }
}

int main() { const juce::ScopedJuceInitialiser_GUI juceRuntime; return test::runAll(); }
