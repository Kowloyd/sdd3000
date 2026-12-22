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
    for (auto& engine : engines)
    {
        engine.setParameters (reader.read());
        engine.prepare (sampleRate);
    }
    setLatencySamples (engines[0].getLatencySamples());
}

void RackDelayProcessor::reset()
{
    for (auto& engine : engines)
        engine.reset();
}

bool RackDelayProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

void RackDelayProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals noDenormals;
    const auto parameters = reader.read();
    const int inputs = juce::jmin (getTotalNumInputChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    float headroom = -100.0f;
    for (int ch = 0; ch < inputs; ++ch)
    {
        auto& engine = engines[static_cast<size_t> (ch)];
        engine.setParameters (parameters);
        auto* data = buffer.getWritePointer (ch);
        engine.process (data, data, numSamples);
        headroom = juce::jmax (headroom, engine.takeHeadroomDb());
    }
    headroomDb.store (headroom, std::memory_order_relaxed);

    for (int ch = inputs; ch < getTotalNumOutputChannels(); ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
}

double RackDelayProcessor::getTailLengthSeconds() const { return rackdelay::hw::maxDelayMs / 1000.0; }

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
