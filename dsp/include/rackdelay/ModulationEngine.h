#pragma once
#include "ClockCalibration.h"
#include "LinearSmoother.h"
#include <cstdint>

namespace rackdelay
{
enum class Waveform { triangle, square, random, envelope };

struct ModulationSettings
{
    Waveform waveform = Waveform::triangle;
    float intensity = 0.0f;                      ///< 0..10
    float frequency = 3.0f;                      ///< 0..10, see ModulationEngine::rateHz
};

/** The modulation section: LFO, random generator and envelope follower, driving the memory clock.

    Every source passes through the same shaping circuit, which is why the triangle has a
    rounded bottom and a sharp top. Higher control voltage means a faster clock, so a shorter
    delay. The range itself comes from ClockCalibration alone.

    One instance serves both channels: the original has one clock.                           */
class ModulationEngine
{
public:
    void prepare (double hostSampleRate, const ClockCalibration&) noexcept;
    void reset() noexcept;
    void set (const ModulationSettings&) noexcept;

    /** `volts` is the signal after the input amplifier. Returns the memory clock in Hz. */
    double next (float volts) noexcept;

    /** State of the front panel's FREQUENCY LED. */
    bool isLedOn() const noexcept { return phase < 0.5; }

    static double rateHz (double knob) noexcept;

private:
    double source (float volts) noexcept;
    double nextRandom() noexcept;

    ClockCalibration clock;
    ModulationSettings settings;
    LinearSmoother intensity;
    double sampleSeconds = 1.0 / 48000.0, phase = 0.0, phaseStep = 0.0;
    double held = 0.5, smoothed = 0.5, randomCoefficient = 0.0;
    double coupling = 0.0, couplingCoefficient = 0.0, capacitor = 0.0, charge = 0.0, discharge = 0.0;
    uint32_t noise = 1;
};
} // namespace rackdelay
