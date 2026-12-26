#pragma once
#include "ClockCalibration.h"
#include "HardwareReference.h"
#include <cmath>
#include <complex>
#include <vector>

namespace rackdelay
{
/** Exact responses of the original circuits, straight from the component values.
    They are the design target for the digital filters and the reference in the tests. */
namespace circuit
{
using Complex = std::complex<double>;
Complex preEmphasis (double hz);
Complex feedbackNetwork (double hz);
/** IC15-2 complete: de-emphasis, LOW and HIGH together, as they load each other. 0 = flat, then as on the panel. */
Complex toneStage (int low, int high, double hz);
inline Complex deEmphasis (double hz) { return toneStage (0, 0, hz); }
/** Corner frequencies (Hz) of the LOW ladder; unused ones are 0. */
struct LadderPoles { double hz[3] { 0.0, 0.0, 0.0 }; };
LadderPoles lowFilterPoles (int low);
Complex sallenKey (const hw::SallenKey&, double hz);
Complex antiAlias (double hz);
Complex reconstruction (double hz);
}

struct BiquadCoefficients
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
};

/** Direct form I: the memory holds real input and output values, not scaled internal states.

    That matters because the coefficients jump whenever a square wave switches the clock. The
    analogue filter's output does not jump then, and with this form neither does ours; with
    the usual transposed form every switch would produce a click.                           */
class Biquad
{
public:
    void reset() noexcept { x1 = x2 = y1 = y2 = 0.0f; }

    float process (float x, const BiquadCoefficients& c) noexcept
    {
        const float y = flush (c.b0 * x + c.b1 * x1 + c.b2 * x2 - c.a1 * y1 - c.a2 * y2);
        x2 = x1; x1 = x;
        y2 = y1; y1 = y;
        return y;
    }

private:
    /** Ends the decay at -300 dB, so silence never costs denormal arithmetic, whatever the host's CPU flags. */
    static float flush (float v) noexcept { return std::abs (v) < 1.0e-15f ? 0.0f : v; }

    float x1 = 0.0f, x2 = 0.0f, y1 = 0.0f, y2 = 0.0f;
};

/** Removes DC the way a coupling capacitor does. The corner sits at a few hertz, so its small
    shift when the clock is swept is ignored.                                               */
class CouplingCapacitor
{
public:
    void prepare (double cornerHz, double rate) noexcept
    {
        coefficient = 1.0 - std::exp (-2.0 * 3.14159265358979323846 * cornerHz / rate);
        reset();
    }
    void reset() noexcept { charge = 0.0; }
    float process (float x) noexcept
    {
        charge += coefficient * (x - charge);
        if (std::abs (charge) < 1.0e-15) charge = 0.0;
        return static_cast<float> (x - charge);
    }

private:
    double charge = 0.0, coefficient = 0.0;
};

/** All analogue filters around the converter, running at the memory clock.

    The real filters do not move when the clock is swept, so their digital coefficients
    must. They are tabulated over the clock range and interpolated: the set of stable
    second-order coefficients is convex, so every in-between value is stable too.        */
class AnalogFilterBank
{
public:
    void prepare (const ClockCalibration&);
    void reset() noexcept;
    void setClock (double clockHz) noexcept;

    /** Panel positions: 0 is FLAT, then 125/250/500 Hz and 8/4/2 kHz. Changes blend over 8 ms. */
    void setSwitches (int low, int high) noexcept;
    void snapSwitches() noexcept;

    /** Call once per clock tick, before the filters. */
    void advance() noexcept
    {
        if (lowSwitch.moving() || highSwitch.moving())
            moveSwitches();
    }

    float preEmphasis (float x) noexcept { return state[0].process (x, active.section[0]); }

    float antiAlias (float x) noexcept
    {
        for (size_t i = 1; i <= 4; ++i) x = state[i].process (x, active.section[i]);
        return x;
    }

    float feedback (float x) noexcept { return state[10].process (x, active.section[10]); }

    /** D/A hold droop, reconstruction filter, de-emphasis, HIGH and LOW. */
    float reconstructAndDeEmphasise (float x) noexcept
    {
        for (size_t i = 5; i < 10; ++i) x = state[i].process (x, active.section[i]);
        x = highState.process (x, activeHigh);
        for (size_t i = 0; i < 3; ++i) x = lowState[i].process (x, activeLow[i]);
        return x;
    }

private:
    static constexpr size_t numSections = 11; // pre, 4 anti-alias, hold, 3 reconstruction, de-emphasis, feedback
    static constexpr int tablePoints = 128;
    struct Set
    {
        BiquadCoefficients section[numSections];
        BiquadCoefficients high[4], low[4][3];
    };

    /** A panel switch that blends between positions. The latest request wins after the current blend. */
    struct PanelSwitch
    {
        static constexpr int length = 512;
        int current = 0, next = 0, requested = 0, step = 0;
        bool moving() const noexcept { return step > 0 || requested != current; }
        float advance() noexcept;
    };

    static Set design (double clockHz);
    void moveSwitches() noexcept;
    void updateSwitched() noexcept;

    std::vector<Set> table;
    double tableStart = 0.0, tableScale = 1.0, currentClock = 0.0;
    Set active;                    // the table at the current clock
    BiquadCoefficients activeHigh, activeLow[3];
    Biquad state[numSections], highState, lowState[3];
    PanelSwitch lowSwitch, highSwitch;
    float lowMix = 0.0f, highMix = 0.0f;
};
} // namespace rackdelay
