#pragma once
#include "AnalogFilters.h"
#include "AnalogInputStage.h"
#include "AnalogOutputStage.h"
#include "ClockDomainBridge.h"
#include "DelayMemory.h"
#include "LinearSmoother.h"
#include "ModulationEngine.h"
#include "StereoRouter.h"
#include "VintageConverter.h"
#include <array>
#include <vector>

namespace rackdelay
{
struct EngineParameters
{
    InputSettings input;
    double delayMs = 250.0;                            ///< 0..1023
    float feedback = 0.0f;                             ///< 0..10, front-panel FEEDBACK; oscillates from about 7
    bool feedbackInvert = false;                       ///< REGENERATION INV
    int lowFilter = 0, highFilter = 0;                 ///< 0 flat; 125/250/500 Hz; 8/4/2 kHz. In the whole delayed path
    bool hold = false;                                 ///< loop the last 1.023 s
    ModulationSettings modulation;
    ConverterMode converter = ConverterMode::original; ///< clean is an extension
    float balance = 0.5f;                              ///< 0 = direct only, 1 = effect only
    bool outputInvert = false;                         ///< OUTPUT INV: polarity of the effect in the mix
    OutputMode outputMode = OutputMode::stereo;        ///< which outputs feed left and right
    bool effectBypass = false;                         ///< the front-panel BYPASS: direct signal, still through the preamp
    int outputAttenuator = 0;                          ///< 0: +4 dBm, 1: -10 dBm, 2: -20 dBm
    float outputTrimDb = 0.0f;                         ///< extension: the hardware has no output level knob
    bool hostBypass = false;                           ///< extension: the untouched input
};

/** The complete unit. No JUCE, no locks, no allocation after prepare().

    The original is mono: one path, several outputs. For stereo tracks there is a second path,
    but both share one modulation section and so one memory clock; the envelope follower hears
    the louder one. With a stereo input both paths always run, so that switching the output
    mode never finds a stale memory.                                                        */
class DelayEngine
{
public:
    static constexpr int maxChannels = 2;

    /** Allocates. Never call from the audio thread. */
    void prepare (double hostSampleRate, const ClockCalibration& = {});
    void reset() noexcept;

    /** Real-time safe; changes are smoothed. */
    void setParameters (const EngineParameters&) noexcept;

    /** Processes in place: 1 in / 1 out, 1 in / 2 out or 2 in / 2 out. A single output is always +MIX. */
    void process (float* const* channelData, int numInputs, int numOutputs, int numSamples) noexcept;

    /** Mono convenience. In-place use (input == output) is allowed. */
    void process (const float* input, float* output, int numSamples) noexcept;

    /** Direct, effect and host-bypass paths all share this delay. */
    int getLatencySamples() const noexcept { return channels[0].getLatencySamples() + AnalogOutputStage::latency; }

    /** Peak on the HEADROOM scale, in dB, since the previous call. Red LED at +3. */
    float takeHeadroomDb() noexcept;

    bool isModulationLedOn() const noexcept { return modulation.isLedOn(); }

private:
    class Channel
    {
    public:
        void prepare (double hostSampleRate, const ClockCalibration&);
        void reset() noexcept;
        void apply (const EngineParameters&) noexcept;

        /** The input amplifier; its output also feeds the envelope follower. */
        float amplify (float input) noexcept;
        /** From there to the output mixer, at the given memory clock. */
        StereoRouter::Path delay (float volts, double clockHz, bool updateFilters) noexcept;

        int getLatencySamples() const noexcept { return AnalogInputStage::latency + bridge.getLatencySamples(); }

        float meterPeak = 0.0f;

    private:
        /** Everything between the two resamplers; runs once per memory clock. */
        float tick (float volts) noexcept;
        float effectFromMemory() noexcept;

        AnalogInputStage inputStage;
        ClockDomainBridge bridge;
        AnalogFilterBank filters;
        DelayMemory memory;
        CouplingCapacitor couplingC39, couplingC44, couplingC8;
        LinearSmoother effectSend, feedback;
        std::vector<float> directRing;
        size_t directPosition = 0;
        float lastEffect = 0.0f;
        bool quantise = true;
    };

    void applyOutputs() noexcept;

    ClockCalibration clock;
    EngineParameters params;
    ModulationEngine modulation;
    std::array<Channel, maxChannels> channels;
    StereoRouter router;
    std::array<AnalogOutputStage, maxChannels> outputStages;
    std::array<std::vector<float>, maxChannels> bypassRings;
    size_t bypassPosition = 0;
    LinearSmoother outputGain, hostBypass;
    int filterCountdown = 0;
    bool singleOutput = false;
};
} // namespace rackdelay
