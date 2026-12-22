#pragma once
/*  Every hardware number used by the DSP, with its origin.

    [VERIFIED]   printed in KORG's service manual (SM) or owner's manual (OM)
    [SCHEMATIC]  component value read from the service manual's circuit diagram
    [DERIVED]    calculated from the two kinds above
    [ESTIMATE]   our engineering approximation; not documented by KORG

    docs/AUTHENTICITY.md lists how each behaviour is classified.                */

namespace rackdelay::hw
{
// ---- Memory and clock -------------------------------------------------------
inline constexpr int memoryWords = 65536;   // [VERIFIED] OM p.18, "over 65 thousand words"
inline constexpr int maxDelayMs  = 1023;    // [VERIFIED] SM p.1, 1 ms steps
inline constexpr int wordsPerMs  = 64;      // [DERIVED]  64 kHz clock, SM p.15
static_assert (maxDelayMs * wordsPerMs < memoryWords, "longest delay must fit the original memory");

// ---- Levels -----------------------------------------------------------------
inline constexpr double dBm0PeakVolts = 1.0960155108391487; // [VERIFIED] 0 dBm = 0.775 V rms (SM p.1), as a sine peak

/** [DERIVED] Largest op-amp swing: the +21 dBm maximum output (SM p.1) as a sine peak.
    [ESTIMATE] The same limit is assumed for the internal TL072 stages, which share the supply. */
inline constexpr double opAmpSwing = 12.297;

/** [ESTIMATE] Our digital alignment: 0 dBFS = +22 dBm, so nominal +4 dBm sits at -18 dBFS. */
inline constexpr double voltsAtFullScale = 13.798;

// ---- Input amplifier, IC1 ---------------------------------------------------
inline constexpr double levelPot       = 100.0e3;                       // [SCHEMATIC] VR101, linear
inline constexpr double inputResistor[] { 163.3e3, 33.3e3, 3.3e3 };     // [SCHEMATIC] R6+R7+R8, R6+R7, R6 for +4, -10, -30 dBm
inline constexpr double couplingC3     = 4.7e-6;                        // [SCHEMATIC]
inline constexpr double outputCouplingHz = 1.0;                         // [ESTIMATE] C7 10 uF into its varying load

// ---- Output amplifier, IC21 -------------------------------------------------
inline constexpr double outputGain = 360.0 / 110.0;                     // [SCHEMATIC] R122 / R118, DIRECT output
inline constexpr double outputAttenuatorDb[] { 0.0, -14.0, -24.0 };     // [VERIFIED] +4, -10, -20 dBm, SM p.1

// ---- Emphasis ---------------------------------------------------------------
inline constexpr double preR14 = 43.0e3, preR15 = 22.0e3, preR16 = 43.0e3, preC9 = 1.0e-9, preC10 = 47.0e-12;   // [SCHEMATIC] IC2-1
inline constexpr double deR91 = 1.2e3, deR97 = 510.0, deC42 = 47.0e-9, deR94 = 13.0e3, deR92 = 16.0e3;          // [SCHEMATIC] IC15-2

// ---- Low-pass filters: equal-resistor, unity-gain Sallen-Key sections ---------
struct SallenKey { double r, cFeedback, cGround; };
inline constexpr SallenKey antiAlias[]      { { 13.0e3, 1.5e-9, 1.0e-9 }, { 13.0e3, 1.0e-9, 680.0e-12 },
                                              { 10.0e3, 2.7e-9, 330.0e-12 }, { 10.0e3, 6.8e-9, 120.0e-12 } };   // [SCHEMATIC] IC2-IC4
inline constexpr SallenKey reconstruction[] { { 13.0e3, 1.0e-9, 680.0e-12 }, { 10.0e3, 1.0e-9, 680.0e-12 },
                                              { 8.2e3, 5.6e-9, 220.0e-12 } };                                   // [SCHEMATIC] IC15, IC16

// ---- Converter, KLM-801 -----------------------------------------------------
inline constexpr double converterDriveGain = 1.0 + 2.7 / 1.5;                       // [SCHEMATIC] R29/R28, IC4-2
inline constexpr double rangeDivider    = (3.01 + 1.00) / 1.00;                     // [SCHEMATIC] R14/R13 and R41/R40, 0.1 %
inline constexpr double rangeThreshold  = 15.0 * 4.75 / (18.2 + 4.75);              // [DERIVED]   R17/R23, R18/R24: 3.10 V
inline constexpr double adcBufferGain   = 1.0 + 2.0 / 6.2;                          // [SCHEMATIC] R9/R10, IC11
inline constexpr int    adcCodes        = 4096;                                     // [SCHEMATIC] AM6012, 12 bits
inline constexpr double referenceVolts  = 15.0 * 1000.0 / (1000.0 + 432.0);         // [DERIVED]   R6/R8
inline constexpr double adcHalfSpan     = 4.0 * referenceVolts / 10.0e3 * 2.49e3 / 2.0; // [DERIVED] AM6012 output is 4 x Iref, into R3: 5.22 V
inline constexpr double adcStep         = 2.0 * adcHalfSpan / adcCodes;

// ---- Headroom meter ---------------------------------------------------------
/** [ESTIMATE] 0 dB is placed 3 dB under the delay path's low-frequency clip point, so the
    red +3 dB LED means "clipping". The LED driver's true reference is not legible.       */
inline constexpr double meterZeroVolts = opAmpSwing / converterDriveGain * 0.7071067811865476;
} // namespace rackdelay::hw
