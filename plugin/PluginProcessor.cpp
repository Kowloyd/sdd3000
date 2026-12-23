#include "PluginProcessor.h"

RackDelayProcessor::RackDelayProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "RackDelayState", params::createLayout()),
      reader (state),
      bypassParameter (state.getParameter (params::hostBypassId))
{
}

void RackDelayProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParameters (reader.read());
    engine.prepare (sampleRate);
    setLatencySamples (engine.getLatencySamples());
}

void RackDelayProcessor::reset() { engine.reset(); }

bool RackDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

void RackDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals noDenormals;
    const int inputs = juce::jmin (getTotalNumInputChannels(), rackdelay::DelayEngine::maxChannels);
    const int numSamples = buffer.getNumSamples();

    engine.setParameters (reader.read());
    engine.process (buffer.getArrayOfWritePointers(), inputs, numSamples);
    headroomDb.store (engine.takeHeadroomDb(), std::memory_order_relaxed);
    modulationLed.store (engine.isModulationLedOn(), std::memory_order_relaxed);

    for (int ch = inputs; ch < getTotalNumOutputChannels(); ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
}

double RackDelayProcessor::getTailLengthSeconds() const
{
    const auto p = reader.read();
    const double loopGain = p.feedback / 7.0; // unity at 7, where oscillation begins
    if (p.hold || loopGain >= 0.98)
        return std::numeric_limits<double>::infinity();

    const double repeats = loopGain < 0.01 ? 1.0 : 1.0 + std::ceil (-3.0 / std::log10 (loopGain)); // to -60 dB
    return repeats * 1.6 * rackdelay::hw::maxDelayMs / 1000.0; // 1.6: slowest modulated clock
}

juce::AudioProcessorEditor* RackDelayProcessor::createEditor()
{
    // Every control shown is live. The designed panel replaces this in Phase 8.
    return new juce::GenericAudioProcessorEditor (*this);
}

void RackDelayProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    if (const auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destination);
}

void RackDelayProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RackDelayProcessor(); }
