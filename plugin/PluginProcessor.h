#pragma once
#include "Parameters.h"
#include <juce_audio_processors/juce_audio_processors.h>

/** Thin wrapper: maps host parameters and buses on to the JUCE-free engine. */
class RackDelayProcessor final : public juce::AudioProcessor
{
public:
    RackDelayProcessor();

    void prepareToPlay (double sampleRate, int maximumBlockSize) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParameter; }

    /** Latest block's peak on the HEADROOM scale, for the front panel. Any thread. */
    float getHeadroomDb() const noexcept { return headroomDb.load (std::memory_order_relaxed); }

    /** State of the FREQUENCY LED, for the front panel. Any thread. */
    bool isModulationLedOn() const noexcept { return modulationLed.load (std::memory_order_relaxed); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    juce::AudioProcessorValueTreeState state;
    params::Reader reader;
    juce::AudioProcessorParameter* bypassParameter = nullptr;
    std::atomic<float> headroomDb { -100.0f };
    std::atomic<bool> modulationLed { false };
    rackdelay::DelayEngine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackDelayProcessor)
};
