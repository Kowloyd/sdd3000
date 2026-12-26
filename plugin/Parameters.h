#pragma once
#include "rackdelay/DelayEngine.h"
#include "rackdelay/TempoSync.h"
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>

/** Host-visible parameters. IDs are permanent: sessions and presets depend on them. */
namespace params
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

inline constexpr auto hostBypassId = "bypass";
inline constexpr auto tapId = "tap";
inline constexpr auto tapTempoId = "tapTempo";

enum class TimeMode { milliseconds, hostSync, tapTempo };

/** Lock-free view of all parameters for the audio thread. */
class Reader
{
public:
    explicit Reader (juce::AudioProcessorValueTreeState&);
    /** Everything the engine needs. `hostBpm` is 0 when the host reports no tempo. */
    rackdelay::EngineParameters read (double hostBpm = 0.0) const noexcept;

    /** The delay in use: the DELAY TIME control, or a note at the host's or the tapped tempo. */
    rackdelay::SyncedDelay delay (double hostBpm) const noexcept;

private:
    using Value = std::atomic<float>*;
    // Hardware controls
    Value inputAttenuator, inputLevel, delayTime, feedback, feedbackInvert, lowFilter, highFilter, hold,
          waveform, intensity, frequency, balance, outputInvert, effectBypass, outputAttenuator;
    // Extensions
    Value preampOn, preampMode, converter, outputMode, timeMode, syncNote, tapTempo, outputTrim, hostBypass;
};
}
