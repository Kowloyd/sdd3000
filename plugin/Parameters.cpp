#include "Parameters.h"

namespace
{
constexpr int version = 1;
juce::ParameterID id (const char* name) { return { name, version }; }

std::unique_ptr<juce::AudioParameterChoice> choice (const char* name, const char* title, juce::StringArray items, int initial = 0)
{
    return std::make_unique<juce::AudioParameterChoice> (id (name), title, items, initial);
}
}

juce::AudioProcessorValueTreeState::ParameterLayout params::createLayout()
{
    using Group = juce::AudioProcessorParameterGroup;
    using Float = juce::AudioParameterFloat;
    using Bool = juce::AudioParameterBool;
    const juce::NormalisableRange<float> dial (0.0f, 10.0f, 0.01f); // numbered like the front panel

    auto hardware = std::make_unique<Group> ("hardware", "Hardware controls", "|");
    hardware->addChild (choice ("inputAttenuator", "Input Attenuator", { "+4 dBm", "-10 dBm", "-30 dBm" }));
    hardware->addChild (std::make_unique<Float> (id ("inputLevel"), "Input Level", dial, 5.0f));
    hardware->addChild (std::make_unique<juce::AudioParameterInt> (id ("delayTime"), "Delay Time", 0, rackdelay::hw::maxDelayMs, 250,
                                                                   juce::AudioParameterIntAttributes().withLabel ("ms")));
    hardware->addChild (std::make_unique<Float> (id ("feedback"), "Feedback", dial, 3.0f));
    hardware->addChild (std::make_unique<Bool> (id ("feedbackInvert"), "Feedback Inv", false));
    hardware->addChild (choice ("lowFilter", "Low Filter", { "Flat", "125 Hz", "250 Hz", "500 Hz" }));
    hardware->addChild (choice ("highFilter", "High Filter", { "Flat", "8 kHz", "4 kHz", "2 kHz" }));
    hardware->addChild (std::make_unique<Bool> (id ("hold"), "Hold", false));
    hardware->addChild (choice ("waveform", "Mod Waveform", { "Triangle", "Square", "Random", "Envelope" }));
    hardware->addChild (std::make_unique<Float> (id ("intensity"), "Mod Intensity", dial, 0.0f));
    hardware->addChild (std::make_unique<Float> (id ("frequency"), "Mod Frequency", dial, 3.0f));
    hardware->addChild (std::make_unique<Float> (id ("balance"), "Effect Balance", dial, 4.0f));
    hardware->addChild (std::make_unique<Bool> (id ("outputInvert"), "Output Inv", false));
    hardware->addChild (std::make_unique<Bool> (id ("effectBypass"), "Effect Bypass", false));
    hardware->addChild (choice ("outputAttenuator", "Output Attenuator", { "+4 dBm", "-10 dBm", "-20 dBm" }));

    auto extensions = std::make_unique<Group> ("extensions", "Extensions", "|");
    extensions->addChild (std::make_unique<Bool> (id ("preampOn"), "Preamp", true));
    extensions->addChild (choice ("preampMode", "Preamp Mode", { "Original Preamp", "Warm Drive" }));
    extensions->addChild (choice ("converter", "Converter", { "Original", "Clean" }));
    extensions->addChild (choice ("outputMode", "Output Mode", { "Stereo", "Mono", "Direct / +Mix", "+Mix / -Mix" }));

    juce::StringArray notes;
    for (const auto& note : rackdelay::noteLengths)
        notes.add (note.name);
    extensions->addChild (choice ("timeMode", "Time Mode", { "Milliseconds", "Host Sync", "Tap Tempo" }));
    extensions->addChild (choice ("syncNote", "Sync Note", notes, 2));
    extensions->addChild (std::make_unique<Float> (id (tapTempoId), "Tap Tempo",
                                                   juce::NormalisableRange<float> (static_cast<float> (rackdelay::TapTempo::slowest), static_cast<float> (rackdelay::TapTempo::fastest), 0.1f), 120.0f,
                                                   juce::AudioParameterFloatAttributes().withLabel ("BPM")));
    // Every change of this switch, on or off, counts as one tap.
    extensions->addChild (std::make_unique<Bool> (id (tapId), "Tap", false));
    extensions->addChild (std::make_unique<Float> (id ("outputTrim"), "Output Trim", juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                   juce::AudioParameterFloatAttributes().withLabel ("dB")));
    extensions->addChild (std::make_unique<Bool> (id (hostBypassId), "Bypass", false));

    return { std::move (hardware), std::move (extensions) };
}

params::Reader::Reader (juce::AudioProcessorValueTreeState& s)
    : inputAttenuator (s.getRawParameterValue ("inputAttenuator")), inputLevel (s.getRawParameterValue ("inputLevel")),
      delayTime (s.getRawParameterValue ("delayTime")), feedback (s.getRawParameterValue ("feedback")),
      feedbackInvert (s.getRawParameterValue ("feedbackInvert")), lowFilter (s.getRawParameterValue ("lowFilter")),
      highFilter (s.getRawParameterValue ("highFilter")), hold (s.getRawParameterValue ("hold")),
      waveform (s.getRawParameterValue ("waveform")), intensity (s.getRawParameterValue ("intensity")),
      frequency (s.getRawParameterValue ("frequency")), balance (s.getRawParameterValue ("balance")), outputInvert (s.getRawParameterValue ("outputInvert")),
      effectBypass (s.getRawParameterValue ("effectBypass")), outputAttenuator (s.getRawParameterValue ("outputAttenuator")),
      preampOn (s.getRawParameterValue ("preampOn")), preampMode (s.getRawParameterValue ("preampMode")),
      converter (s.getRawParameterValue ("converter")), outputMode (s.getRawParameterValue ("outputMode")),
      timeMode (s.getRawParameterValue ("timeMode")), syncNote (s.getRawParameterValue ("syncNote")),
      tapTempo (s.getRawParameterValue (tapTempoId)), outputTrim (s.getRawParameterValue ("outputTrim")),
      hostBypass (s.getRawParameterValue (hostBypassId))
{
}

rackdelay::SyncedDelay params::Reader::delay (double hostBpm) const noexcept
{
    const auto mode = static_cast<TimeMode> (juce::roundToInt (timeMode->load (std::memory_order_relaxed)));
    if (mode == TimeMode::milliseconds)
        return { delayTime->load (std::memory_order_relaxed), 0 };

    const double tapped = tapTempo->load (std::memory_order_relaxed);
    return rackdelay::syncedDelay (mode == TimeMode::hostSync && hostBpm > 0.0 ? hostBpm : tapped,
                                   juce::roundToInt (syncNote->load (std::memory_order_relaxed)));
}

rackdelay::EngineParameters params::Reader::read (double hostBpm) const noexcept
{
    const auto value = [] (Value v) { return v->load (std::memory_order_relaxed); };
    const auto isOn = [&] (Value v) { return value (v) > 0.5f; };

    rackdelay::EngineParameters p;
    p.input.attenuator = juce::roundToInt (value (inputAttenuator));
    p.input.level = value (inputLevel);
    p.input.preampOn = isOn (preampOn);
    p.input.mode = isOn (preampMode) ? rackdelay::PreampMode::warmDrive : rackdelay::PreampMode::original;
    p.delayMs = delay (hostBpm).milliseconds;
    p.feedback = value (feedback);
    p.feedbackInvert = isOn (feedbackInvert);
    p.lowFilter = juce::roundToInt (value (lowFilter));
    p.highFilter = juce::roundToInt (value (highFilter));
    p.hold = isOn (hold);
    p.modulation.waveform = static_cast<rackdelay::Waveform> (juce::roundToInt (value (waveform)));
    p.modulation.intensity = value (intensity);
    p.modulation.frequency = value (frequency);
    p.outputInvert = isOn (outputInvert);
    p.converter = isOn (converter) ? rackdelay::ConverterMode::clean : rackdelay::ConverterMode::original;
    p.balance = value (balance) * 0.1f;
    p.outputMode = static_cast<rackdelay::OutputMode> (juce::roundToInt (value (outputMode)));
    p.effectBypass = isOn (effectBypass);
    p.outputAttenuator = juce::roundToInt (value (outputAttenuator));
    p.outputTrimDb = value (outputTrim);
    p.hostBypass = isOn (hostBypass);
    return p;
}
