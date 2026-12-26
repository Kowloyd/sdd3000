#pragma once
#include "Parameters.h"
#include "PresetManager.h"
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>

/** Thin wrapper: maps host parameters and buses on to the JUCE-free engine. */
class RackDelayProcessor final : public juce::AudioProcessor,
                                 private juce::AudioProcessorValueTreeState::Listener,
                                 private juce::Timer
{
public:
    /** `presetFolder` is only given by tests; hosts use the user's own folder. */
    explicit RackDelayProcessor (juce::File presetFolder = PresetManager::defaultUserFolder());
    ~RackDelayProcessor() override;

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

    /** Peak on the HEADROOM scale since the previous call, for the front panel. */
    float takeHeadroomDb() noexcept { return headroomDb.exchange (-100.0f, std::memory_order_relaxed); }

    /** The host's tempo, or 0 when it reports none. Any thread. */
    double getHostBpm() const noexcept { return hostBpm.load (std::memory_order_relaxed); }

    juce::RangedAudioParameter& getParameterById (const char* id) const;

    /** Remembered with the session, so that the window reopens at its size. Message thread. */
    int getWindowWidth() const;
    void setWindowWidth (int);

    /** State of the FREQUENCY LED, for the front panel. Any thread. */
    bool isModulationLedOn() const noexcept { return modulationLed.load (std::memory_order_relaxed); }

    /** The delay time actually set, in ms, after tempo sync. For the display. Any thread. */
    float getDelayMs() const noexcept { return delayMs.load (std::memory_order_relaxed); }

    /** True when the chosen note is too long for the memory and a shorter one is used. */
    bool isSyncNoteShortened() const noexcept { return noteShortened.load (std::memory_order_relaxed); }

    /** The factory bank, as the Audio Unit's own preset menu. VST3 has the plug-in's browser only,
        because there a program list would add an automatable parameter to every session.        */
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    PresetManager& getPresets() noexcept { return presets; }

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void timerCallback() override;
    void updateHostTempo();
    void setTapTempo (double bpm);

    juce::AudioProcessorValueTreeState state;
    params::Reader reader;
    PresetManager presets;
    juce::AudioProcessorParameter* bypassParameter = nullptr;
    std::atomic<float> headroomDb { -100.0f };
    std::atomic<bool> modulationLed { false };
    std::atomic<float> delayMs { 0.0f };
    std::atomic<bool> noteShortened { false };

    // A tap from the user is timed by the wall clock, an automated one by the song's own
    // samples, so that offline renders are exact. Each has its own history and thread.
    rackdelay::TapTempo tapsByHand, tapsByAutomation;
    std::atomic<double> automatedTempo { 0.0 };
    std::atomic<bool> restoringState { false };
    double secondsProcessed = 0.0;
    std::atomic<double> hostBpm { 0.0 };
    rackdelay::DelayEngine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RackDelayProcessor)
};
