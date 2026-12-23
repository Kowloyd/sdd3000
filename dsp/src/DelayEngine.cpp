#include "rackdelay/DelayEngine.h"
#include <algorithm>
#include <cmath>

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

void DelayEngine::Channel::prepare (double hostSampleRate, const ClockCalibration& clock)
{
    inputStage.prepare (hostSampleRate);
    bridge.prepare (hostSampleRate, clock);
    filters.prepare (clock);
    directRing.assign (static_cast<size_t> (bridge.getLatencySamples()), 0.0f);
    bypassRing.assign (static_cast<size_t> (getLatencySamples()), 0.0f);

    couplingC39.prepare (hw::couplingC39Hz, clock.nominalHz);
    couplingC44.prepare (hw::couplingC44Hz, clock.nominalHz);
    couplingC8.prepare (hw::couplingC8Hz, clock.nominalHz);

    effectSend.prepare (clock.nominalHz, 0.005);
    feedback.prepare (clock.nominalHz, 0.02);
    for (auto* smoother : { &polarity, &balance, &outputGain, &hostBypass })
        smoother->prepare (hostSampleRate, 0.02);
}

void DelayEngine::Channel::reset() noexcept
{
    inputStage.reset();
    bridge.reset();
    filters.reset();
    memory.reset();
    outputStage.reset();
    for (auto* capacitor : { &couplingC39, &couplingC44, &couplingC8 })
        capacitor->reset();
    for (auto* smoother : { &effectSend, &feedback, &polarity, &balance, &outputGain, &hostBypass })
        smoother->snapToTarget();
    std::fill (directRing.begin(), directRing.end(), 0.0f);
    std::fill (bypassRing.begin(), bypassRing.end(), 0.0f);
    directPosition = bypassPosition = 0;
    meterPeak = lastEffect = untouched = 0.0f;
}

void DelayEngine::Channel::apply (const EngineParameters& params) noexcept
{
    inputStage.set (params.input);
    memory.setDelayWords (static_cast<int> (std::lround (params.delayMs * hw::wordsPerMs)));
    memory.setHold (params.hold);
    filters.setSwitches (params.lowFilter, params.highFilter);
    quantise = params.converter == ConverterMode::original;
    feedback.setTarget (params.feedback * (params.feedbackInvert ? -0.1f : 0.1f));
    polarity.setTarget (params.outputInvert ? -1.0f : 1.0f);
    effectSend.setTarget (params.effectBypass ? 0.0f : 1.0f);
    balance.setTarget (params.effectBypass ? 0.0f : params.balance);
    outputGain.setTarget (static_cast<float> (std::pow (10.0, 0.05 * (hw::outputAttenuatorDb[params.outputAttenuator] + params.outputTrimDb))
                                              / hw::voltsAtFullScale));
    hostBypass.setTarget (params.hostBypass ? 1.0f : 0.0f);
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
    const float x = std::isfinite (input) ? std::clamp (input, -1.0e3f, 1.0e3f) : 0.0f;
    untouched = exchange (bypassRing, bypassPosition, x);
    return inputStage.process (x * static_cast<float> (hw::voltsAtFullScale));
}

float DelayEngine::Channel::finish (float volts, double clockHz, bool updateFilters) noexcept
{
    if (updateFilters)
        filters.setClock (clockHz);

    const float effect = bridge.process (volts, clockHz, [this] (float v) noexcept { return tick (v); });
    const float direct = exchange (directRing, directPosition, volts);

    const float b = balance.next();
    const float mixed = outputStage.process (direct + b * (effect * polarity.next() - direct)) * outputGain.next();
    const float h = hostBypass.next();
    return h == 1.0f ? untouched : mixed + h * (untouched - mixed);
}

// ---- Unit ----------------------------------------------------------------------

void DelayEngine::prepare (double hostSampleRate, const ClockCalibration& calibration)
{
    clock = calibration;
    modulation.prepare (hostSampleRate, clock);
    for (auto& channel : channels)
        channel.prepare (hostSampleRate, clock);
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
    params.effectBypass = p.effectBypass;
    params.outputAttenuator = std::clamp (p.outputAttenuator, 0, 2);
    assignIfFinite (params.outputTrimDb, p.outputTrimDb, -60.0f, 12.0f);
    params.hostBypass = p.hostBypass;
    params.modulation = p.modulation;

    modulation.set (params.modulation);
    for (auto& channel : channels)
        channel.apply (params);
}

void DelayEngine::process (float* const* channelData, int numChannels, int numSamples) noexcept
{
    const auto count = static_cast<size_t> (std::clamp (numChannels, 0, maxChannels));

    for (int i = 0; i < numSamples; ++i)
    {
        std::array<float, maxChannels> volts {};
        for (size_t c = 0; c < count; ++c)
            volts[c] = channels[c].amplify (channelData[c][i]);

        const float loudest = std::abs (volts[1]) > std::abs (volts[0]) ? volts[1] : volts[0];
        const double clockHz = modulation.next (loudest);

        // The filters stay put while the clock moves; refreshing them every 8 samples is ample.
        const bool updateFilters = filterCountdown == 0;
        filterCountdown = (filterCountdown + 1) & 7;

        for (size_t c = 0; c < count; ++c)
            channelData[c][i] = channels[c].finish (volts[c], clockHz, updateFilters);
    }
}

void DelayEngine::process (const float* input, float* output, int numSamples) noexcept
{
    if (input != output)
        std::copy (input, input + numSamples, output);
    process (&output, 1, numSamples);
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
