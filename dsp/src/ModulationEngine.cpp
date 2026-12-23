#include "rackdelay/ModulationEngine.h"
#include "rackdelay/HardwareReference.h"
#include <algorithm>
#include <cmath>

namespace rackdelay
{
namespace
{
double onePole (double timeConstant, double sampleSeconds) { return 1.0 - std::exp (-sampleSeconds / timeConstant); }
}

double ModulationEngine::rateHz (double knob) noexcept
{
    return hw::slowestLfoHz * std::pow (hw::fastestLfoHz / hw::slowestLfoHz, knob * 0.1);
}

void ModulationEngine::prepare (double hostSampleRate, const ClockCalibration& calibration) noexcept
{
    clock = calibration;
    sampleSeconds = 1.0 / hostSampleRate;
    intensity.prepare (hostSampleRate, 0.02);
    randomCoefficient = onePole (hw::randomSmoothingSeconds, sampleSeconds);
    couplingCoefficient = onePole (hw::envelopeCouplingSeconds, sampleSeconds);
    charge = onePole (hw::envelopeAttackSeconds, sampleSeconds);
    discharge = onePole (hw::envelopeReleaseSeconds, sampleSeconds);
    set (settings);
    reset();
}

void ModulationEngine::reset() noexcept
{
    intensity.snapToTarget();
    phase = coupling = capacitor = 0.0;
    noise = 0x2545F491u;              // fixed, so that a render is repeatable
    held = smoothed = nextRandom();
}

void ModulationEngine::set (const ModulationSettings& s) noexcept
{
    settings.waveform = s.waveform;
    if (std::isfinite (s.intensity)) settings.intensity = std::clamp (s.intensity, 0.0f, 10.0f);
    if (std::isfinite (s.frequency)) settings.frequency = std::clamp (s.frequency, 0.0f, 10.0f);
    intensity.setTarget (settings.intensity * 0.1f);
    phaseStep = rateHz (settings.frequency) * sampleSeconds;
}

double ModulationEngine::nextRandom() noexcept
{
    noise ^= noise << 13;
    noise ^= noise >> 17;
    noise ^= noise << 5;
    return hw::randomSpan * static_cast<double> (noise) / 4294967295.0;
}

double ModulationEngine::source (float volts) noexcept
{
    phase += phaseStep;
    if (phase >= 1.0)
    {
        phase -= 1.0;
        held = nextRandom();
    }
    smoothed += randomCoefficient * (held - smoothed);

    // Half-wave rectifier IC22-1, then C62 charged through R149 and discharged through R148.
    coupling += couplingCoefficient * (volts - coupling);
    const double rectified = std::clamp ((coupling - volts) * hw::envelopeGain, 0.0, hw::envelopeLimitVolts);
    capacitor += (rectified > capacitor ? charge : discharge) * (std::max (rectified, 0.0) - capacitor);
    if (capacitor < 1.0e-12) capacitor = 0.0;
    if (std::abs (coupling) < 1.0e-12) coupling = 0.0;

    switch (settings.waveform)
    {
        case Waveform::triangle: return 1.0 - std::abs (2.0 * phase - 1.0);
        case Waveform::square:   return phase < 0.5 ? 1.0 : 0.0;
        case Waveform::random:   return smoothed;
        case Waveform::envelope: return capacitor * hw::envelopeDivider / hw::sourceSpanVolts;
    }
    return 0.0;
}

double ModulationEngine::next (float volts) noexcept
{
    const double u = std::min (source (volts), 1.0);
    const double depth = intensity.next();
    if (depth == 0.0)
        return clock.nominalHz;

    const double full = clock.slowestHz + (clock.fastestHz - clock.slowestHz) * std::pow (u, hw::shaperExponent);
    return clock.nominalHz + depth * (full - clock.nominalHz);
}
} // namespace rackdelay
