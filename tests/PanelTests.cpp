// Phase 8: the front panel. RACKDELAY_SNAPSHOT=folder saves pictures of it.
#include "PluginFixture.h"
#include <atomic>
#include <cmath>
#include <set>
#include <thread>

namespace
{
template <typename T> void collect (juce::Component& c, std::vector<T*>& out)
{
    for (auto* child : c.getChildren()) { if (auto* t = dynamic_cast<T*> (child)) out.push_back (t); collect (*child, out); }
}
template <typename T> std::vector<T*> all (juce::Component& c) { std::vector<T*> v; collect (c, v); return v; }

struct Window : Fixture
{
    std::unique_ptr<juce::AudioProcessorEditor> editor { plugin.createEditor() };

    juce::Button& button (const juce::String& title, int nth = 0)
    {
        for (auto* b : all<juce::Button> (*editor)) if (b->getTitle() == title && nth-- == 0) return *b;
        std::printf ("no button %s\n", title.toRawUTF8()); std::abort();
    }
    ParameterSlider& control (const char* id)
    {
        for (auto* s : all<ParameterSlider> (*editor)) if (s->getTitle() == p (id).getName (64)) return *s;
        std::printf ("no control %s\n", id); std::abort();
    }
    void press (const juce::String& title, int nth = 0) { button (title, nth).onClick(); }
    void save (const char* name, float scale = 1.0f)
    {
        const auto folderName = juce::SystemStats::getEnvironmentVariable ("RACKDELAY_SNAPSHOT", {}); if (folderName.isEmpty()) return;
        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
        auto file = juce::File (folderName).getChildFile (name); file.deleteFile(); juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, scale), out);
    }
};
}

TEST ("every knob, switch and value field moves its parameter and follows it")
{
    Window w;
    for (const char* id : { "inputAttenuator", "inputLevel", "delayTime", "feedback", "lowFilter", "highFilter", "waveform", "intensity", "frequency", "balance", "outputAttenuator", "tapTempo", "outputTrim" })
    {
        auto& c = w.control (id);
        for (double x : { 0.0, 0.5, 1.0 })
        {
            const double v = static_cast<double> (w.p (id).getNormalisableRange().snapToLegalValue (static_cast<float> (c.getMinimum() + x * (c.getMaximum() - c.getMinimum()))));
            c.setValue (v, juce::sendNotificationSync); CHECK (std::abs (w.get (id) - static_cast<float> (v)) < 0.02f, "%s: parameter %.3f, control %.3f", id, static_cast<double> (w.get (id)), v);
        }
        w.p (id).setValueNotifyingHost (0.0f); CHECK (std::abs (c.getValue() - c.getMinimum()) < 0.02, "%s does not follow: %.3f", id, c.getValue());
    }
}

TEST ("every button on the panel works")
{
    Window w;
    for (const char* id : { "feedbackInvert", "hold", "outputInvert", "effectBypass" })
    {
        auto& b = w.button (w.p (id).getName (64));
        b.setToggleState (true, juce::sendNotificationSync); CHECK (w.get (id) > 0.5f, "%s stays off", id);
        w.set (id, 0.0f); CHECK (! b.getToggleState(), "%s does not follow", id);
    }
    w.set ("delayTime", 1022.0f); w.press ("Up"); w.press ("Up"); CHECK (w.get ("delayTime") == 1023.0f, "%.0f", static_cast<double> (w.get ("delayTime")));
    w.press ("Down"); CHECK (w.get ("delayTime") == 1022.0f, "%.0f", static_cast<double> (w.get ("delayTime")));

    w.presets.load (4); w.press ("Program"); w.press ("Up"); CHECK (w.presets.getCurrentIndex() == 5, "%d", w.presets.getCurrentIndex());
    w.press ("Down"); w.press ("Down"); CHECK (w.presets.getCurrentIndex() == 3, "%d", w.presets.getCurrentIndex()); w.press ("Program");
}

TEST ("the plugin options work")
{
    Window w;
    w.press ("Off"); CHECK (w.get ("preampOn") < 0.5f, "preamp is on");
    w.press ("Warm Drive"); CHECK (w.get ("preampOn") > 0.5f && w.get ("preampMode") == 1.0f, "no warm drive");
    w.press ("Original", 0); CHECK (w.get ("preampOn") > 0.5f && w.get ("preampMode") == 0.0f, "no original preamp");
    w.press ("Clean"); CHECK (w.get ("converter") == 1.0f, "no clean converter"); w.press ("Original", 1); CHECK (w.get ("converter") == 0.0f, "no original converter");
    w.press ("Mono"); CHECK (w.get ("outputMode") == 1.0f, "not mono"); w.press ("Direct / +Mix"); CHECK (w.get ("outputMode") == 2.0f, "not direct/mix"); w.press ("Stereo"); CHECK (w.get ("outputMode") == 0.0f, "not stereo");
    CHECK (w.button ("Stereo").getToggleState() && ! w.button ("Mono").getToggleState(), "wrong key is down");
    w.press ("Host"); CHECK (w.get ("timeMode") == 1.0f, "not host");
    w.set ("syncNote", 3.0f); w.press ("Up"); CHECK (w.get ("syncNote") == 2.0f, "Up gave note %.0f", static_cast<double> (w.get ("syncNote"))); w.press ("Down"); w.press ("Down"); CHECK (w.get ("syncNote") == 4.0f, "Down gave note %.0f", static_cast<double> (w.get ("syncNote")));
    w.press ("ms"); const float before = w.get ("tap"); w.press ("Tap", 1); CHECK (w.get ("tap") != before && w.get ("timeMode") == 2.0f, "the tap key does not tap");
}

TEST ("every parameter except the host's bypass has a control")
{
    Window w; std::set<juce::String> titles;
    for (auto* s : all<ParameterSlider> (*w.editor)) titles.insert (s->getTitle());
    for (auto* b : all<PanelButton> (*w.editor)) titles.insert (b->getTitle());
    const std::set<juce::String> keys { "preampOn", "preampMode", "converter", "outputMode", "timeMode", "syncNote", "tap" }; // checked above
    for (auto* q : w.plugin.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q); r != nullptr && r != w.plugin.getBypassParameter())
            CHECK (titles.count (r->getName (64)) == 1 || keys.count (r->getParameterID()) == 1, "%s has no control", r->getParameterID().toRawUTF8());
}

TEST ("controls stay inside the panel and do not cover each other")
{
    Window w; const auto panels = all<FrontPanel> (*w.editor); CHECK (panels.size() == 1, "%zu panels", panels.size()); auto& panel = *panels[0];
    // Knobs are compared by the round part that takes the mouse.
    const auto area = [] (juce::Component& c) { return dynamic_cast<Knob*> (&c) != nullptr ? c.getBounds().withTrimmedTop (32).withTrimmedBottom (50).reduced (22, 0) : c.getBounds(); };
    for (int i = 1; i < panel.getNumChildComponents(); ++i)
    {
        auto& a = *panel.getChildComponent (i); CHECK (panel.getLocalBounds().contains (area (a)) && ! a.getBounds().isEmpty(), "%s at %s", a.getTitle().toRawUTF8(), a.getBounds().toString().toRawUTF8());
        for (int k = i + 1; k < panel.getNumChildComponents(); ++k) { auto& b = *panel.getChildComponent (k); CHECK (! area (a).intersects (area (b)), "%s (%s) covers %s (%s)", a.getTitle().toRawUTF8(), a.getBounds().toString().toRawUTF8(), b.getTitle().toRawUTF8(), b.getBounds().toString().toRawUTF8()); }
    }
}

TEST ("the window keeps its proportions, and its size returns with the session")
{
    { Window fresh; CHECK (fresh.editor->getWidth() > 900, "a new window is %d wide", fresh.editor->getWidth()); }
    Window w; const double ratio = static_cast<double> (FrontPanel::width) / FrontPanel::height;
    for (int width : { 900, 1100, 1720 }) { w.editor->setSize (width, juce::roundToInt (width / ratio)); const auto b = w.editor->getLocalArea (all<FrontPanel> (*w.editor)[0], juce::Rectangle<int> (0, 0, FrontPanel::width, FrontPanel::height)); CHECK (std::abs (b.getWidth() - width) <= 2, "panel %d in window %d", b.getWidth(), width); }
    w.editor->setSize (1000, juce::roundToInt (1000 / ratio)); w.editor.reset(); juce::MemoryBlock state; w.plugin.getStateInformation (state);
    Fixture other; other.plugin.setStateInformation (state.getData(), static_cast<int> (state.getSize())); const std::unique_ptr<juce::AudioProcessorEditor> again (other.plugin.createEditor()); CHECK (again->getWidth() == 1000 || again->getWidth() == 983, "%d", again->getWidth()); // 983: 96% of xvfb's default screen
}

TEST ("the window opens and closes repeatedly while audio runs")
{
    Fixture f; f.plugin.prepareToPlay (48000.0, 128); std::atomic<bool> stop { false }; std::atomic<int> blocks { 0 };
    std::thread audio ([&] { juce::MidiBuffer midi; while (! stop) { juce::AudioBuffer<float> b (2, 128); for (int i = 0; i < 128; ++i) { b.setSample (0, i, 0.2f); b.setSample (1, i, -0.2f); } f.plugin.processBlock (b, midi); ++blocks; } });
    for (int i = 0; i < 25; ++i) { const std::unique_ptr<juce::AudioProcessorEditor> a (f.plugin.createEditor()); f.presets.load (i); juce::MessageManager::getInstance()->runDispatchLoopUntil (20); }
    stop = true; audio.join(); CHECK (blocks > 100, "%d blocks", blocks.load());
}

TEST ("pictures of the panel")
{
    Window w; w.presets.load (4); w.set ("inputLevel", 6.0f); w.plugin.prepareToPlay (48000.0, 512); juce::MidiBuffer midi; juce::AudioBuffer<float> b (2, 512);
    const auto sound = [&] { for (int k = 0; k < 40; ++k) { for (int i = 0; i < 512; ++i) { const float v = 0.35f * std::sin (static_cast<float> (k * 512 + i) * 0.06f); b.setSample (0, i, v); b.setSample (1, i, v); } w.plugin.processBlock (b, midi); } };
    const auto size = [&] (int width) { w.editor->setSize (width, juce::roundToInt (static_cast<double> (width) * FrontPanel::height / FrontPanel::width)); };
    size (1720); sound(); w.save ("large.png"); size (1290); sound(); w.save ("normal.png"); size (900); sound(); w.save ("small.png");
    size (1720); w.presets.load (20); w.set ("timeMode", 2.0f); w.set ("tapTempo", 92.5f); w.set ("syncNote", 1.0f); w.set ("hold", 1.0f); w.set ("preampMode", 1.0f); w.set ("outputMode", 3.0f); w.set ("waveform", 2.0f); w.press ("Program"); sound(); w.save ("synced.png");
}
