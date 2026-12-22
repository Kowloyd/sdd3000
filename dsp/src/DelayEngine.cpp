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

void DelayEngine::prepare (double hostSampleRate, const ClockCalibration& calibration)
{
    clock = calibration;
    setParameters (params); // re-clamps the clock to this calibration

    inputStage.prepare (hostSampleRate);
    bridge.prepare (hostSampleRate, clock);
    filters.prepare (clock);
    directRing.assign (static_cast<size_t> (bridge.getLatencySamples()), 0.0f);
    bypassRing.assign (static_cast<size_t> (getLatencySamples()), 0.0f);

    effectSend.prepare (clock.nominalHz, 0.005);
    balance.prepare (hostSampleRate, 0.02);
    outputGain.prepare (hostSampleRate, 0.02);
    hostBypass.prepare (hostSampleRate, 0.02);
    reset();
}

void DelayEngine::reset() noexcept
{
    applyTargets();
    inputStage.reset();
    bridge.reset();
    filters.reset();
    memory.reset();
    outputStage.reset();
    for (auto* smoother : { &effectSend, &balance, &outputGain, &hostBypass })
        smoother->snapToTarget();
    std::fill (directRing.begin(), directRing.end(), 0.0f);
    std::fill (bypassRing.begin(), bypassRing.end(), 0.0f);
    directPosition = bypassPosition = 0;
    meterPeak = 0.0f;
}

void DelayEngine::setParameters (const EngineParameters& p) noexcept
{
    params.input.attenuator = p.input.attenuator;
    assignIfFinite (params.input.level, p.input.level, 0.0f, 10.0f);
    params.input.preampOn = p.input.preampOn;
    params.input.mode = p.input.mode;
    assignIfFinite (params.delayMs, p.delayMs, 0.0, static_cast<double> (hw::maxDelayMs));
    params.converter = p.converter;
    assignIfFinite (params.balance, p.balance, 0.0f, 1.0f);
    params.effectBypass = p.effectBypass;
    params.outputAttenuator = std::clamp (p.outputAttenuator, 0, 2);
    assignIfFinite (params.outputTrimDb, p.outputTrimDb, -60.0f, 12.0f);
    params.hostBypass = p.hostBypass;
    assignIfFinite (params.clockHz, p.clockHz == 0.0 ? clock.nominalHz : p.clockHz, clock.lowerLimitHz(), clock.upperLimitHz());
    applyTargets();
}

void DelayEngine::applyTargets() noexcept
{
    inputStage.set (params.input);
    memory.setDelayWords (static_cast<int> (std::lround (params.delayMs * hw::wordsPerMs)));
    effectSend.setTarget (params.effectBypass ? 0.0f : 1.0f);
    balance.setTarget (params.effectBypass ? 0.0f : params.balance);
    outputGain.setTarget (static_cast<float> (std::pow (10.0, 0.05 * (hw::outputAttenuatorDb[params.outputAttenuator] + params.outputTrimDb))
                                              / hw::voltsAtFullScale));
    hostBypass.setTarget (params.hostBypass ? 1.0f : 0.0f);
}

float DelayEngine::tick (float volts) noexcept
{
    constexpr auto swing = static_cast<float> (hw::opAmpSwing);

    const float emphasised = std::clamp (filters.preEmphasis (volts), -swing, swing);
    meterPeak = std::max (meterPeak, std::abs (emphasised));

    // IC4-2 clips just ahead of the sample-and-hold with no filter in between, so in the
    // hardware too its harmonics fold back around the memory clock. Clipping at the clock
    // rate therefore reproduces the original aliasing; it is not a shortcut.
    const float atSampler = std::clamp (filters.antiAlias (emphasised) * effectSend.next() * static_cast<float> (hw::converterDriveGain),
                                        -swing, swing);

    const float converted = params.converter == ConverterMode::original
                                ? VintageConverter::decode (VintageConverter::encode (atSampler))
                                : atSampler;

    constexpr auto returnGain = static_cast<float> (hw::adcBufferGain / hw::rangeDivider);
    return filters.reconstructAndDeEmphasise (memory.tick (converted) * returnGain);
}

void DelayEngine::process (const float* input, float* output, int numSamples) noexcept
{
    filters.setClock (params.clockHz);

    for (int i = 0; i < numSamples; ++i)
    {
        const float x = std::isfinite (input[i]) ? std::clamp (input[i], -1.0e3f, 1.0e3f) : 0.0f;

        const float volts = inputStage.process (x * static_cast<float> (hw::voltsAtFullScale));
        const float effect = bridge.process (volts, params.clockHz, [this] (float v) noexcept { return tick (v); });
        const float direct = exchange (directRing, directPosition, volts);

        const float b = balance.next();
        const float wetDry = outputStage.process (direct + b * (effect - direct)) * outputGain.next();

        const float untouched = exchange (bypassRing, bypassPosition, x);
        const float h = hostBypass.next();
        output[i] = h == 1.0f ? untouched : wetDry + h * (untouched - wetDry);
    }
}

float DelayEngine::takeHeadroomDb() noexcept
{
    const float db = 20.0f * std::log10 (std::max (meterPeak / static_cast<float> (hw::meterZeroVolts), 1.0e-5f));
    meterPeak = 0.0f;
    return db;
}
} // namespace rackdelay
