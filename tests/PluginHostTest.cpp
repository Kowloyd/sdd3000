// Loads the finished VST3 binary the way a DAW does and exercises it from outside.
#include "TestHarness.h"
#include <juce_audio_processors/juce_audio_processors.h>

static juce::String pluginPath;

static std::unique_ptr<juce::AudioPluginInstance> load (double rate, int block)
{
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, pluginPath);
    if (found.isEmpty()) return {};
    juce::String error;
    auto p = format.createInstanceFromDescription (*found[0], rate, block, error);
    if (p == nullptr) std::printf ("  %s\n", error.toRawUTF8());
    return p;
}

static juce::AudioProcessorParameter* find (juce::AudioProcessor& p, const char* name)
{
    for (auto* q : p.getParameters()) if (q->getName (64) == name) return q;
    return nullptr;
}

/** Position of the largest output sample for an impulse at 100, using uneven block sizes. */
static int echoPosition (juce::AudioPluginInstance& p, int channels, int outputChannel, int total)
{
    const int sizes[] = { 1, 64, 17, 512, 333 };
    juce::MidiBuffer midi; int done = 0, best = -1, n = 0; float peak = 0.01f;
    while (done < total)
    {
        const int len = juce::jmin (sizes[n++ % 5], total - done);
        juce::AudioBuffer<float> b (juce::jmax (channels, p.getTotalNumOutputChannels()), len); b.clear();
        if (100 >= done && 100 < done + len) for (int c = 0; c < channels; ++c) b.setSample (c, 100 - done, 0.5f);
        p.processBlock (b, midi);
        for (int i = 0; i < len; ++i) if (std::abs (b.getSample (outputChannel, i)) > peak) { peak = std::abs (b.getSample (outputChannel, i)); best = done + i; }
        done += len;
    }
    return best;
}

TEST ("VST3 loads, reports latency and times echoes correctly at every rate")
{
    for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        auto p = load (fs, 512); CHECK (p != nullptr, "could not load"); if (! p) return;
        // Measured against 0 ms, because the modelled analogue filters add their own small delay.
        int at[2] {};
        for (int k = 0; k < 2; ++k)
        {
            find (*p, "Delay Time")->setValue (static_cast<float> (k) * 100.0f / 1023.0f); find (*p, "Effect Balance")->setValue (1.0f);
            p->prepareToPlay (fs, 512); echoPosition (*p, 2, 1, static_cast<int> (fs * 0.05)); p->reset();
            at[k] = echoPosition (*p, 2, 1, static_cast<int> (fs * 0.2));
        }
        CHECK (p->getLatencySamples() > 0, "no latency reported");
        CHECK (at[1] - at[0] == juce::roundToInt (fs * 0.1), "%.0f Hz: 100 ms measured as %d samples", fs, at[1] - at[0]);
        const double extraMs = (at[0] - 100 - p->getLatencySamples()) * 1000.0 / fs;
        CHECK (extraMs > 0.0 && extraMs < 0.25, "analogue filter delay %.3f ms", extraMs);
        p->releaseResources();
    }
}

TEST ("mono, mono-to-stereo and stereo buses all work")
{
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    for (auto [in, out] : { std::pair { mono, mono }, std::pair { mono, stereo }, std::pair { stereo, stereo } })
    {
        auto p = load (48000.0, 512); if (! p) { CHECK (false, "could not load"); return; }
        juce::AudioProcessor::BusesLayout l; l.inputBuses.add (in); l.outputBuses.add (out);
        CHECK (p->setBusesLayout (l), "layout %d>%d refused", in.size(), out.size());
        find (*p, "Delay Time")->setValue (0.1f); find (*p, "Effect Balance")->setValue (1.0f);
        p->prepareToPlay (48000.0, 512);
        CHECK (echoPosition (*p, in.size(), out.size() - 1, 12000) > 4000, "no echo on last output");
    }
}

TEST ("defaults are the authentic settings")
{
    auto p = load (48000.0, 512); if (! p) { CHECK (false, "could not load"); return; }
    const auto text = [&] (const char* n) { auto* q = find (*p, n); return q == nullptr ? juce::String ("missing") : q->getText (q->getValue(), 64); };
    CHECK (text ("Preamp Mode") == "Original Preamp", "preamp default is %s", text ("Preamp Mode").toRawUTF8());
    CHECK (text ("Converter") == "Original", "converter default is %s", text ("Converter").toRawUTF8());
    CHECK (text ("Input Attenuator") == "+4 dBm", "input default is %s", text ("Input Attenuator").toRawUTF8());
}

TEST ("Phase 4 controls reach the engine")
{
    auto p = load (48000.0, 512); if (! p) { CHECK (false, "could not load"); return; }
    for (const char* n : { "Feedback", "Feedback Inv", "Low Filter", "High Filter", "Hold", "Output Inv" }) CHECK (find (*p, n) != nullptr, "%s is missing", n);
    find (*p, "Delay Time")->setValue (100.0f / 1023.0f); find (*p, "Effect Balance")->setValue (1.0f);
    const auto late = [&] (float feedback, float hold) // peak long after the first echo has gone
    {
        find (*p, "Feedback")->setValue (feedback); find (*p, "Hold")->setValue (0.0f); p->prepareToPlay (48000.0, 512); p->reset();
        echoPosition (*p, 2, 0, 9600); find (*p, "Hold")->setValue (hold); juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer midi; float peak = 0.0f;
        for (int i = 0; i < 280; ++i) { b.clear(); p->processBlock (b, midi); if (i > 150) peak = juce::jmax (peak, b.getMagnitude (0, 512)); }
        return peak;
    };
    const float none = late (0.0f, 0.0f), repeats = late (0.6f, 0.0f), held = late (0.0f, 1.0f);
    // At FEEDBACK 6 an impulse loses 1.4 dB per repeat in the bass and more in the treble, so by
    // the 18th repeat it is faint; without feedback there must be nothing at all.
    CHECK (none < 1.0e-6f && repeats > 1.0e-3f && held > 0.05f, "late peaks: %.4f plain, %.4f feedback, %.4f hold", none, repeats, held);
    find (*p, "Feedback")->setValue (0.0f); find (*p, "Hold")->setValue (0.0f); p->processBlock (*std::make_unique<juce::AudioBuffer<float>> (2, 64), *std::make_unique<juce::MidiBuffer>());
    CHECK (p->getTailLengthSeconds() < 2.0, "tail %.1f s without feedback", p->getTailLengthSeconds());
}

TEST ("modulation reaches the engine, identically in both channels")
{
    auto p = load (48000.0, 512); if (! p) { CHECK (false, "could not load"); return; }
    find (*p, "Delay Time")->setValue (20.0f / 1023.0f); find (*p, "Effect Balance")->setValue (1.0f); find (*p, "Feedback")->setValue (0.0f); find (*p, "Mod Frequency")->setValue (0.8f);
    const auto render = [&] (float intensity)
    {
        find (*p, "Mod Intensity")->setValue (intensity); p->prepareToPlay (48000.0, 512); p->reset(); std::vector<float> out; juce::MidiBuffer midi;
        for (int k = 0; k < 60; ++k)
        {
            juce::AudioBuffer<float> b (2, 512); for (int i = 0; i < 512; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, 0.1f * std::sin (0.06f * static_cast<float> (k * 512 + i)));
            p->processBlock (b, midi); for (int i = 0; i < 512; ++i) { out.push_back (b.getSample (0, i)); if (! juce::exactlyEqual (b.getSample (0, i), b.getSample (1, i))) return std::vector<float>(); }
        }
        return out;
    };
    const auto still = render (0.0f), moving = render (1.0f); CHECK (! still.empty() && ! moving.empty(), "channels differ"); if (still.size() != moving.size()) return;
    float difference = 0; for (size_t i = 10000; i < still.size(); ++i) difference = juce::jmax (difference, std::abs (still[i] - moving[i])); CHECK (difference > 0.05f, "intensity has no effect: %.4f", difference);
}

TEST ("state survives save and restore, and damaged state is ignored")
{
    auto a = load (48000.0, 512), b = load (48000.0, 512); if (! a || ! b) { CHECK (false, "could not load"); return; }
    a->prepareToPlay (48000.0, 512); b->prepareToPlay (48000.0, 512);
    find (*a, "Delay Time")->setValue (777.0f / 1023.0f); find (*a, "Effect Balance")->setValue (0.63f);
    juce::AudioBuffer<float> buf (2, 64); buf.clear(); juce::MidiBuffer midi; a->processBlock (buf, midi);
    juce::MemoryBlock saved; a->getStateInformation (saved);
    b->setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    CHECK (find (*b, "Delay Time")->getText (find (*b, "Delay Time")->getValue(), 32).getIntValue() == 777, "delay not restored: %f", find (*b, "Delay Time")->getValue());
    CHECK (std::abs (find (*b, "Effect Balance")->getValue() - 0.63f) < 1.0e-3f, "balance not restored");
    const char junk[] = "not a preset"; b->setStateInformation (junk, sizeof (junk)); b->processBlock (buf, midi);
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("usage: PluginHostTest <path to .vst3>\n"); return 2; }
    const juce::ScopedJuceInitialiser_GUI juceRuntime;
    pluginPath = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName();
    return test::runAll();
}
