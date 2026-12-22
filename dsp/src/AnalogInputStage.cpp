#include "rackdelay/AnalogInputStage.h"
#include <algorithm>
#include <cmath>

namespace rackdelay
{
namespace
{
constexpr double pi = 3.14159265358979323846;
double onePole (double hz, double fs) { return 1.0 - std::exp (-2.0 * pi * hz / fs); }

/** Extension, not hardware: voiced by us. Unity slope at zero; the bias makes the two halves
    of the wave differ, which adds even harmonics. The integral is analytic.               */
struct WarmCurve
{
    static constexpr double knee = 3.3, bias = 0.18;
    double offset = std::tanh (bias), slope = 1.0 - offset * offset;

    double removed (double v) const noexcept { return v - knee * (std::tanh (v / knee + bias) - offset) / slope; }
    double integral (double v) const noexcept
    {
        const double u = std::abs (v / knee + bias);
        const double logCosh = u + std::log1p (std::exp (-2.0 * u)); // minus ln 2, which cancels
        return 0.5 * v * v - knee * (knee * logCosh - offset * v) / slope;
    }
};

/** ORIGINAL at warmth 0, WARM DRIVE at 1, crossfaded in between. */
struct PreampCurve
{
    const WarmCurve& warm;
    double warmth;
    SupplyLimit original { hw::opAmpSwing };

    double removed (double v) const noexcept { return blend (original.removed (v), [&] { return warm.removed (v); }); }
    double integral (double v) const noexcept { return blend (original.integral (v), [&] { return warm.integral (v); }); }

    template <typename Function>
    double blend (double a, Function&& b) const noexcept { return warmth == 0.0 ? a : a + warmth * (b() - a); }
};

const WarmCurve warmCurve;
}

void AnalogInputStage::prepare (double hostSampleRate) noexcept
{
    hostRate = hostSampleRate;
    gain.prepare (hostRate, 0.02);
    warmth.prepare (hostRate, 0.02);
    preampMix.prepare (hostRate, 0.02);
    outputCoefficient = onePole (hw::outputCouplingHz, hostRate);
    reset();
}

void AnalogInputStage::reset() noexcept
{
    shaper.reset();
    cleanRing.fill (0.0f);
    cleanPosition = 0;
    inputLow = outputLow = 0.0;
    gain.snapToTarget();
    warmth.snapToTarget();
    preampMix.snapToTarget();
}

void AnalogInputStage::set (const InputSettings& s) noexcept
{
    const int range = std::clamp (s.attenuator, 0, 2);
    gain.setTarget (static_cast<float> (gainFor (range, std::clamp (s.level, 0.0f, 10.0f))));
    warmth.setTarget (s.mode == PreampMode::warmDrive ? 1.0f : 0.0f);
    preampMix.setTarget (s.preampOn ? 1.0f : 0.0f);
    inputCoefficient = onePole (1.0 / (2.0 * pi * hw::inputResistor[range] * hw::couplingC3), hostRate);
}

float AnalogInputStage::process (float volts) noexcept
{
    inputLow += inputCoefficient * (volts - inputLow);
    const float driven = static_cast<float> (volts - inputLow) * gain.next();

    const float shaped = shaper.process (driven, PreampCurve { warmCurve, warmth.next() });

    outputLow += outputCoefficient * (shaped - outputLow);
    if (std::abs (outputLow) < 1.0e-15) outputLow = 0.0;
    if (std::abs (inputLow) < 1.0e-15) inputLow = 0.0;
    const float amplified = static_cast<float> (shaped - outputLow);

    const float clean = cleanRing[cleanPosition] * static_cast<float> (cleanGain());
    cleanRing[cleanPosition] = volts;
    cleanPosition = (cleanPosition + 1) % cleanRing.size();

    const float m = preampMix.next();
    return clean + m * (amplified - clean);
}
} // namespace rackdelay
