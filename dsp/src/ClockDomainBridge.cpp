#include "rackdelay/ClockDomainBridge.h"
#include <algorithm>

namespace rackdelay
{
void ClockDomainBridge::prepare (double hostSampleRate, const ClockCalibration& clock)
{
    hostRate = hostSampleRate;
    nominalRatio = clock.nominalHz / hostRate;
    kernelHostSamples = SincKernel::halfWidthSeconds * hostRate;
    inputLookahead = static_cast<int> (std::ceil (kernelHostSamples));

    // A kernel that starts while the clock is fast needs more ticks than a slow
    // clock delivers in the same time, so allow for the worst possible drop.
    const double worstDrop = clock.upperLimitHz() / clock.lowerLimitHz();
    outputLookahead = static_cast<int> (std::ceil (kernelHostSamples * worstDrop)) + 1;

    // All rings share one power-of-two size that covers host samples and ticks.
    const double ticksPerHost = std::max (1.0, clock.upperLimitHz() / hostRate);
    const auto needed = static_cast<size_t> (ticksPerHost * (4.0 * getLatencySamples() + 64.0));
    size_t size = 256;
    while (size < needed)
        size *= 2;

    mask = size - 1;
    inputs.assign (size, 0.0f);
    tickOutputs.assign (size, 0.0f);
    phases.assign (size, {});
    ratios.assign (size, nominalRatio);
    reset();
}

void ClockDomainBridge::reset() noexcept
{
    now = 0;
    std::fill (inputs.begin(), inputs.end(), 0.0f);
    std::fill (tickOutputs.begin(), tickOutputs.end(), 0.0f);
    std::fill (phases.begin(), phases.end(), Phase {});
    std::fill (ratios.begin(), ratios.end(), nominalRatio);
}

float ClockDomainBridge::interpolateInput (int64_t m, double offsetBeforeM) const noexcept
{
    const double secondsPerSample = 1.0 / hostRate;
    const int first = static_cast<int> (std::ceil (-offsetBeforeM - kernelHostSamples));
    const int last  = static_cast<int> (std::floor (-offsetBeforeM + kernelHostSamples));

    float sum = 0.0f, weight = 0.0f;
    for (int j = first; j <= last; ++j)
    {
        const float w = kernel (std::abs (j + offsetBeforeM) * secondsPerSample);
        sum += w * inputs[index (m + j)];
        weight += w;
    }
    return sum / weight;
}

float ClockDomainBridge::interpolateOutput (int64_t hostTime, int64_t newestTick) const noexcept
{
    const Phase p = phases[index (hostTime)];
    const double ticksPerSecond = ratios[index (hostTime)] * hostRate;
    const double secondsPerTick = 1.0 / ticksPerSecond;
    const double half = SincKernel::halfWidthSeconds * ticksPerSecond;
    const int first = static_cast<int> (std::ceil (p.frac - half));
    const int last  = static_cast<int> (std::min<int64_t> (static_cast<int64_t> (std::floor (p.frac + half)),
                                                           newestTick - p.whole));
    float sum = 0.0f, weight = 0.0f;
    for (int j = first; j <= last; ++j)
    {
        const float w = kernel (std::abs (j - p.frac) * secondsPerTick);
        sum += w * tickOutputs[index (p.whole + j)];
        weight += w;
    }
    return weight > 0.0f ? sum / weight : 0.0f;
}
} // namespace rackdelay
