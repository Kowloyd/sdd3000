#pragma once
#include "ClockCalibration.h"
#include "SincKernel.h"
#include <cmath>
#include <cstdint>
#include <vector>

namespace rackdelay
{
/** Runs a callback at the hardware's own (variable) sample clock from inside a
    fixed-rate host stream.

    host samples --sinc--> clock ticks --[callback]--> clock ticks --sinc--> host samples

    Everything inside the callback sees one sample per memory clock, exactly like
    the circuitry between the two sample-and-holds. Sweeping the clock therefore
    bends audio that is ALREADY in the memory, as the real unit does.

    Latency is a fixed number of host samples and does not depend on the clock.  */
class ClockDomainBridge
{
public:
    void prepare (double hostSampleRate, const ClockCalibration& = {});
    void reset() noexcept;

    int getLatencySamples() const noexcept { return inputLookahead + outputLookahead; }

    template <typename TickCallback>
    float process (float input, double clockHz, TickCallback&& tick) noexcept
    {
        // `now` is the newest input. Ticks are computed for the host interval
        // (m-1, m], with m far enough in the past for a complete kernel.
        inputs[index (now)] = input;
        const int64_t m = now - inputLookahead;

        const double ratio = clockHz / hostRate;
        const Phase previous = phases[index (m - 1)];
        Phase current { previous.whole, previous.frac + ratio };

        while (current.frac >= 1.0)
        {
            current.frac -= 1.0;
            ++current.whole;
            // Ticks are evenly spaced inside one host interval.
            const double position = current.fracSince (previous, ratio); // 0..1 within (m-1, m]
            tickOutputs[index (current.whole)] = tick (interpolateInput (m, 1.0 - position));
        }

        phases[index (m)] = current;
        ratios[index (m)] = ratio;

        const float out = interpolateOutput (m - outputLookahead, current.whole);
        ++now;
        return out;
    }

private:
    struct Phase
    {
        int64_t whole = 0;
        double frac = 0.0;

        /** Host-sample fraction, from the interval start, at which tick `whole` fell. */
        double fracSince (const Phase& start, double ratio) const noexcept
        {
            return (static_cast<double> (whole - start.whole) - start.frac) / ratio;
        }
    };

    size_t index (int64_t i) const noexcept { return static_cast<size_t> (i) & mask; }

    float interpolateInput (int64_t m, double offsetBeforeM) const noexcept;
    float interpolateOutput (int64_t hostTime, int64_t newestTick) const noexcept;

    SincKernel kernel;
    double hostRate = 48000.0, nominalRatio = 1.0;
    double kernelHostSamples = 0.0;
    int inputLookahead = 0, outputLookahead = 0;
    size_t mask = 0;
    int64_t now = 0;
    std::vector<float> inputs, tickOutputs;
    std::vector<Phase> phases;
    std::vector<double> ratios;
};
} // namespace rackdelay
