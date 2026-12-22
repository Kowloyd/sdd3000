#pragma once
#include "HardwareReference.h"
#include "LinearSmoother.h"
#include "OversampledShaper.h"
#include <array>

namespace rackdelay
{
enum class PreampMode { original, warmDrive };

struct InputSettings
{
    int attenuator = 0;                          ///< 0: +4 dBm, 1: -10 dBm, 2: -30 dBm
    float level = 5.0f;                          ///< 0..10, front-panel INPUT LEVEL
    bool preampOn = true;                        ///< extension: the hardware preamp is always on
    PreampMode mode = PreampMode::original;
};

/** Input attenuator, INPUT LEVEL and amplifier IC1. Volts in, volts out.

    ORIGINAL: gain = pot / input resistor, the C3 coupling corner (10 Hz on the -30 range,
    negligible on the others), and the TL072's supply limit. It is clean up to that limit and
    clips hard there, because that is what the circuit does.

    WARM DRIVE (extension, not SDD-3000 behaviour): the same gain and coupling, with a smooth,
    slightly asymmetric curve that saturates before the output amplifier would clip.        */
class AnalogInputStage
{
public:
    static constexpr int latency = OversampledShaper::latency;

    void prepare (double hostSampleRate) noexcept;
    void reset() noexcept;
    void set (const InputSettings&) noexcept;
    float process (float volts) noexcept;

    static double gainFor (int attenuator, double level) noexcept
    {
        return hw::levelPot * level * 0.1 / hw::inputResistor[attenuator];
    }

    /** With the preamp off, the signal takes the gain of the reference setting (+4 dBm, LEVEL 5). */
    static double cleanGain() noexcept { return gainFor (0, 5.0); }

private:
    OversampledShaper shaper;
    LinearSmoother gain, warmth, preampMix;
    std::array<float, latency> cleanRing {};
    size_t cleanPosition = 0;
    double hostRate = 48000.0;
    double inputLow = 0.0, outputLow = 0.0;
    double inputCoefficient = 0.0, outputCoefficient = 0.0;
};
} // namespace rackdelay
