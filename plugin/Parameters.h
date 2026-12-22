#pragma once
#include "rackdelay/DelayEngine.h"
#include <juce_audio_processors/juce_audio_processors.h>

/** Host-visible parameters. IDs are permanent: sessions and presets depend on them. */
namespace params
{
juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

inline constexpr auto hostBypassId = "bypass";

/** Lock-free view of all parameters for the audio thread. */
class Reader
{
public:
    explicit Reader (juce::AudioProcessorValueTreeState&);
    rackdelay::EngineParameters read() const noexcept;

private:
    using Value = std::atomic<float>*;
    Value inputAttenuator, inputLevel, delayTime, balance, effectBypass, outputAttenuator;   // hardware controls
    Value preampOn, preampMode, converter, outputTrim, hostBypass;                           // extensions
};
}
