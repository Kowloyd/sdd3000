#include "rackdelay/DelayEngine.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace rackdelay
{
namespace
{
template <typename T>
void assignIfFinite (T& destination, T value, T low, T high) noexcept
{
    if (std::isfinite (value))
        destination = std::clamp (value, low, high);
}

float exchange (std::vector<float>& ring, size_t& position, float value) noexcept
{
    const float old = ring[position];
    ring[position] = value;
    if (++position == ring.size())
        position = 0;
    return old;
}
}

// ---- Channel -----------------------------------------------------------------

void DelayEngine::Channel::prepare (double hostSampleRate, const ClockCalibration& calibration)
{
    inputStage.prepare (hostSampleRate);
    bridge.prepare (hostSampleRate, calibration);
    filters.prepare (calibration);
    directRing.assign (static_cast<size_t> (bridge.getLatencySamples()), 0.0f);

    couplingC39.prepare (hw::couplingC39Hz, calibration.nominalHz);
    couplingC44.prepare (hw::couplingC44Hz, calibration.nominalHz);
    couplingC8.prepare (hw::couplingC8Hz, calibration.nominalHz);

    effectSend.prepare (calibration.nominalHz, 0.005);
    feedback.prepare (calibration.nominalHz, 0.02);
}

void DelayEngine::Channel::reset() noexcept
{
    inputStage.reset();
    bridge.reset();
    filters.reset();
    memory.reset();
    for (auto* capacitor : { &couplingC39, &couplingC44, &couplingC8 })
        capacitor->reset();
    for (auto* smoother : { &effectSend, &feedback })
        smoother->snapToTarget();
    std::fill (directRing.begin(), directRing.end(), 0.0f);
    directPosition = 0;
    meterPeak = lastEffect = 0.0f;
}

void DelayEngine::Channel::apply (const EngineParameters& p) noexcept
{
    inputStage.set (p.input);
    memory.setDelayWords (static_cast<int> (std::lround (p.delayMs * hw::wordsPerMs)));
    memory.setHold (p.hold);
    filters.setSwitches (p.lowFilter, p.highFilter);
    quantise = p.converter == ConverterMode::original;
    feedback.setTarget (p.feedback * (p.feedbackInvert ? -0.1f : 0.1f));
    effectSend.setTarget (p.effectBypass ? 0.0f : 1.0f);
}

float DelayEngine::Channel::effectFromMemory() noexcept
{
    constexpr auto returnGain = static_cast<float> (hw::adcBufferGain / hw::rangeDivider);
    return couplingC44.process (filters.reconstructAndDeEmphasise (couplingC39.process (memory.read() * returnGain)));
}

float DelayEngine::Channel::tick (float volts) noexcept
{
    filters.advance();
    memory.begin();

    // The loop closes within the clock domain. Only at 0 ms, where the word being written is
    // also the one being read, must the feedback come from the previous clock.
    const bool readFirst = memory.canReadBeforeWrite();
    if (readFirst)
        lastEffect = effectFromMemory();
    const float returned = couplingC8.process (filters.feedback (lastEffect)) * feedback.next();

    constexpr auto swing = static_cast<float> (hw::opAmpSwing);

    const float emphasised = std::clamp (filters.preEmphasis (volts) + returned, -swing, swing);
    meterPeak = std::max (meterPeak, std::abs (emphasised));

    // IC4-2 clips just ahead of the sample-and-hold with no filter in between, so in the
    // hardware too its harmonics fold back around the memory clock. Clipping at the clock
    // rate therefore reproduces the original aliasing; it is not a shortcut.
    const float atSampler = std::clamp (filters.antiAlias (emphasised) * effectSend.next() * static_cast<float> (hw::converterDriveGain),
                                        -swing, swing);

    const float converted = quantise
                                ? VintageConverter::decode (VintageConverter::encode (atSampler))
                                : atSampler;

    memory.write (converted);
    if (! readFirst)
        lastEffect = effectFromMemory();
    return lastEffect;
}

float DelayEngine::Channel::amplify (float input) noexcept
{
    return inputStage.process (input * static_cast<float> (hw::voltsAtFullScale));
}

StereoRouter::Path DelayEngine::Channel::delay (float volts, double clockHz, bool updateFilters) noexcept
{
    if (updateFilters)
        filters.setClock (clockHz);

    const float effect = bridge.process (volts, clockHz, [this] (float v) noexcept { return tick (v); });
    return { exchange (directRing, directPosition, volts), effect };
}

// ---- Unit ----------------------------------------------------------------------

void DelayEngine::prepare (double hostSampleRate, const ClockCalibration& calibration)
{
    clock = calibration;
    modulation.prepare (hostSampleRate, clock);
    for (auto& channel : channels)
        channel.prepare (hostSampleRate, clock);
    router.prepare (hostSampleRate);
    outputGain.prepare (hostSampleRate, 0.02);
    hostBypass.prepare (hostSampleRate, 0.02);
    for (auto& ring : bypassRings)
        ring.assign (static_cast<size_t> (getLatencySamples()), 0.0f);
    reset();
}

void DelayEngine::reset() noexcept
{
    modulation.reset();
    for (auto& channel : channels)
    {
        channel.apply (params);
        channel.reset();
    }
    applyOutputs();
    router.reset();
    outputGain.snapToTarget();
    hostBypass.snapToTarget();
    for (auto& stage : outputStages)
        stage.reset();
    for (auto& ring : bypassRings)
        std::fill (ring.begin(), ring.end(), 0.0f);
    bypassPosition = 0;
    filterCountdown = 0;
}

void DelayEngine::setParameters (const EngineParameters& p) noexcept
{
    params.input.attenuator = p.input.attenuator;
    assignIfFinite (params.input.level, p.input.level, 0.0f, 10.0f);
    params.input.preampOn = p.input.preampOn;
    params.input.mode = p.input.mode;
    assignIfFinite (params.delayMs, p.delayMs, 0.0, static_cast<double> (hw::maxDelayMs));
    assignIfFinite (params.feedback, p.feedback, 0.0f, 10.0f);
    params.feedbackInvert = p.feedbackInvert;
    params.lowFilter = p.lowFilter;
    params.highFilter = p.highFilter;
    params.hold = p.hold;
    params.converter = p.converter;
    params.outputInvert = p.outputInvert;
    assignIfFinite (params.balance, p.balance, 0.0f, 1.0f);
    params.outputMode = p.outputMode;
    params.effectBypass = p.effectBypass;
    params.outputAttenuator = std::clamp (p.outputAttenuator, 0, 2);
    assignIfFinite (params.outputTrimDb, p.outputTrimDb, -60.0f, 12.0f);
    params.hostBypass = p.hostBypass;
    params.modulation = p.modulation;

    modulation.set (params.modulation);
    for (auto& channel : channels)
        channel.apply (params);
    applyOutputs();
}

void DelayEngine::applyOutputs() noexcept
{
    router.set (singleOutput ? OutputMode::mono : params.outputMode, params.effectBypass ? 0.0f : params.balance, params.outputInvert);
    outputGain.setTarget (static_cast<float> (std::pow (10.0, 0.05 * (hw::outputAttenuatorDb[params.outputAttenuator] + params.outputTrimDb))
                                              / hw::voltsAtFullScale));
    hostBypass.setTarget (params.hostBypass ? 1.0f : 0.0f);
}

void DelayEngine::process (float* const* channelData, int numInputs, int numOutputs, int numSamples) noexcept
{
    const bool stereoIn = numInputs > 1, stereoOut = numOutputs > 1;
    if (singleOutput == stereoOut)
    {
        singleOutput = ! stereoOut;
        applyOutputs();
    }

    const auto clean = [] (float x) { return std::isfinite (x) ? std::clamp (x, -1.0e3f, 1.0e3f) : 0.0f; };

    for (int i = 0; i < numSamples; ++i)
    {
        std::array<float, maxChannels> input { clean (channelData[0][i]), 0.0f };
        input[1] = stereoIn ? clean (channelData[1][i]) : input[0];

        std::array<float, maxChannels> untouched;
        for (size_t c = 0; c < input.size(); ++c)
            untouched[c] = std::exchange (bypassRings[c][bypassPosition], input[c]);
        if (++bypassPosition == bypassRings[0].size())
            bypassPosition = 0;

        router.sumInput (input[0], input[1]);
        std::array<float, maxChannels> volts { channels[0].amplify (input[0]), 0.0f };
        if (stereoIn)
            volts[1] = channels[1].amplify (input[1]);

        const double clockHz = modulation.next (std::abs (volts[1]) > std::abs (volts[0]) ? volts[1] : volts[0]);

        // The filters stay put while the clock moves; refreshing them every 8 samples is ample.
        const bool updateFilters = filterCountdown == 0;
        filterCountdown = (filterCountdown + 1) & 7;

        const auto first = channels[0].delay (volts[0], clockHz, updateFilters);
        const auto second = stereoIn ? channels[1].delay (volts[1], clockHz, updateFilters) : first;

        std::array<float, maxChannels> mixed;
        router.mix (first, second, mixed[0], mixed[1]);

        const float gain = outputGain.next(), bypass = hostBypass.next();
        for (size_t c = 0; c < (stereoOut ? 2u : 1u); ++c)
        {
            const float processed = outputStages[c].process (mixed[c]) * gain;
            channelData[c][i] = bypass == 1.0f ? untouched[c] : processed + bypass * (untouched[c] - processed);
        }
    }
}

void DelayEngine::process (const float* input, float* output, int numSamples) noexcept
{
    if (input != output)
        std::copy (input, input + numSamples, output);
    process (&output, 1, 1, numSamples);
}

float DelayEngine::takeHeadroomDb() noexcept
{
    float peak = 0.0f;
    for (auto& channel : channels)
    {
        peak = std::max (peak, channel.meterPeak);
        channel.meterPeak = 0.0f;
    }
    return 20.0f * std::log10 (std::max (peak / static_cast<float> (hw::meterZeroVolts), 1.0e-5f));
}
} // namespace rackdelay
