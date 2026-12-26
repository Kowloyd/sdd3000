#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <limits>
#include <utility>

RackDelayProcessor::RackDelayProcessor (juce::File presetFolder)
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "RackDelayState", params::createLayout()),
      reader (state),
      presets (state, std::move (presetFolder)),
      bypassParameter (state.getParameter (params::hostBypassId))
{
    state.addParameterListener (params::tapId, this);
    startTimerHz (20);
}

RackDelayProcessor::~RackDelayProcessor()
{
    stopTimer();
    state.removeParameterListener (params::tapId, this);
}

void RackDelayProcessor::parameterChanged (const juce::String&, float)
{
    if (restoringState.load (std::memory_order_relaxed))
        return;

    if (juce::MessageManager::existsAndIsCurrentThread())
        setTapTempo (tapsByHand.tap (juce::Time::getMillisecondCounterHiRes() * 0.001));
    else
        automatedTempo.store (tapsByAutomation.tap (secondsProcessed), std::memory_order_relaxed); // the timer passes it on
}

void RackDelayProcessor::timerCallback() { setTapTempo (automatedTempo.exchange (0.0, std::memory_order_relaxed)); }

void RackDelayProcessor::setTapTempo (double bpm)
{
    if (bpm > 0.0)
        if (auto* p = state.getParameter (params::tapTempoId))
            p->setValueNotifyingHost (p->convertTo0to1 (static_cast<float> (bpm)));
}

void RackDelayProcessor::updateHostTempo()
{
    // The last known tempo stays in use if the host stops reporting one.
    if (const auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            if (const auto bpm = position->getBpm(); bpm.hasValue() && *bpm > 0.0)
                hostBpm.store (*bpm, std::memory_order_relaxed);
}

void RackDelayProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParameters (reader.read (getHostBpm()));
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

    updateHostTempo();
    const auto delay = reader.delay (getHostBpm());
    delayMs.store (static_cast<float> (delay.milliseconds), std::memory_order_relaxed);
    noteShortened.store (delay.halvings > 0, std::memory_order_relaxed);

    engine.setParameters (reader.read (getHostBpm()));
    engine.process (buffer.getArrayOfWritePointers(), inputs, juce::jmin (getTotalNumOutputChannels(), rackdelay::DelayEngine::maxChannels), numSamples);
    secondsProcessed += numSamples / getSampleRate();
    headroomDb.store (juce::jmax (headroomDb.load (std::memory_order_relaxed), engine.takeHeadroomDb()), std::memory_order_relaxed);
    modulationLed.store (engine.isModulationLedOn(), std::memory_order_relaxed);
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

juce::RangedAudioParameter& RackDelayProcessor::getParameterById (const char* id) const
{
    auto* p = state.getParameter (id);
    jassert (p != nullptr);
    return *p;
}

int RackDelayProcessor::getWindowWidth() const { return juce::jlimit (600, 4000, static_cast<int> (state.state.getProperty ("windowWidth", 1290))); }
void RackDelayProcessor::setWindowWidth (int width) { state.state.setProperty ("windowWidth", width, nullptr); }

juce::AudioProcessorEditor* RackDelayProcessor::createEditor()
{
    return new RackDelayEditor (*this);
}

int RackDelayProcessor::getNumPrograms() { return wrapperType == wrapperType_AudioUnit ? presets.getNumFactoryPresets() : 1; }
int RackDelayProcessor::getCurrentProgram() { const int i = presets.getCurrentIndex(); return i < getNumPrograms() ? juce::jmax (0, i) : 0; }

void RackDelayProcessor::setCurrentProgram (int index)
{
    if (getNumPrograms() > 1 && juce::isPositiveAndBelow (index, getNumPrograms()))
        presets.load (index);
}

const juce::String RackDelayProcessor::getProgramName (int index)
{
    return getNumPrograms() > 1 && juce::isPositiveAndBelow (index, getNumPrograms()) ? presets.getPresets()[static_cast<size_t> (index)].name : juce::String ("Default");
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
        {
            restoringState.store (true, std::memory_order_relaxed); // restoring the TAP switch is not a tap
            // Controls that a session from an older version does not mention must not keep the
            // values they happen to have now.
            for (auto* p : getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p); ranged != nullptr && xml->getChildByAttribute ("id", ranged->getParameterID()) == nullptr)
                    ranged->setValueNotifyingHost (ranged->getDefaultValue());
            state.replaceState (juce::ValueTree::fromXml (*xml));
            restoringState.store (false, std::memory_order_relaxed);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RackDelayProcessor(); }
