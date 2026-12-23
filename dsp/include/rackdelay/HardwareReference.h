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

// ---- HIGH and LOW filters, around IC15-2 ------------------------------------
/** [SCHEMATIC] C47, C46, C45 across R92 for the 8k, 4k and 2k positions: really 6.6, 3.7 and 1.8 kHz. */
inline constexpr double highCapacitor[] { 1.5e-9, 2.7e-9, 5.6e-9 };
/** [SCHEMATIC] LOW is a ladder. 125 Hz uses C50; 250 adds C49 in series; 500 adds C48 as well.
    R96 and R95 go to ground between them, so the higher settings are also steeper.          */
inline constexpr double lowCapacitor[] { 100.0e-9, 100.0e-9, 47.0e-9 };
inline constexpr double lowShunt = 100.0e3;

// ---- Feedback, into the summing node of IC2-1 -------------------------------
inline constexpr double fbR13 = 20.0e3, fbC6 = 3.3e-9, fbC8 = 4.7e-6;   // [SCHEMATIC]
/** [ESTIMATE] R12 is printed as 2.2k or 22k. 2.2k mirrors the input pre-emphasis; 22k would dull every repeat. */
inline constexpr double fbR12 = 2.2e3;
/** [DERIVED] Trimmer VR1 (0-22k), set so that oscillation begins at FEEDBACK 7 as OM p.15 says. */
inline constexpr double fbVR1 = 11.2e3;
/** [ESTIMATE] The front-panel numbers are taken as a linear gain; the CPU's own table is not documented. */

// ---- Coupling capacitors in the delayed path --------------------------------
inline constexpr double couplingC39Hz = 2.7;    // [SCHEMATIC] C39 10 uF into R90 || (R91 + R94)
inline constexpr double couplingC44Hz = 3.5;    // [ESTIMATE]  C44 10 uF into R62 and two attenuator ladders
inline constexpr double couplingC8Hz  = 1.1;    // [DERIVED]   C8 into VR1 + R13

// ---- Modulation ---------------------------------------------------------------
inline constexpr double slowestLfoHz = 0.1, fastestLfoHz = 16.0;        // [VERIFIED] SM p.14, knob at 0 and 10
/** [ESTIMATE] Between them the knob is taken as exponential; the CPU's table is not documented. */

/** [DERIVED] Shaping stage IC23/IC24: control voltage = 2 V + 2 V x source^1.6. Read from two
    drawings in SM p.14: the triangle in Fig. 3 fits 1.6-1.7, the envelope decay in Fig. 4 about 1.5. */
inline constexpr double shaperExponent = 1.6;
inline constexpr double sourceSpanVolts = 4.77;                         // [DERIVED] square-wave high level, R186, R188, R204

inline constexpr double randomSmoothingSeconds = 0.33;                  // [DERIVED] C65 with R167 and the stage's input load
inline constexpr double randomSpan = 0.75;                              // [DERIVED] D17's 5.1 V limit after that load
/** [ESTIMATE] Random values are spread evenly over the span; the noise level is not documented. */

inline constexpr double envelopeGain = 220.0 / 22.0;                    // [SCHEMATIC] R148 / R210
inline constexpr double envelopeAttackSeconds = 100.0 * 10.0e-6;        // [SCHEMATIC] R149 x C62
inline constexpr double envelopeReleaseSeconds = 220.0e3 * 10.0e-6;     // [SCHEMATIC] R148 x C62
inline constexpr double envelopeCouplingSeconds = 22.0e3 * 10.0e-6;     // [SCHEMATIC] R210 x C61
inline constexpr double envelopeDivider = 2.4 / (4.7 + 2.4);            // [SCHEMATIC] R166, R150
inline constexpr double envelopeLimitVolts = 13.4;                      // [ESTIMATE] 4558 output swing less one diode

// ---- HOLD ---------------------------------------------------------------------
inline constexpr int holdWords = maxDelayMs * wordsPerMs;               // [VERIFIED] OM p.7: always the last 1.023 s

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
