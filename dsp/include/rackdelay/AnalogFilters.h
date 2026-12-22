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
Complex deEmphasis (double hz);
Complex sallenKey (const hw::SallenKey&, double hz);
Complex antiAlias (double hz);
Complex reconstruction (double hz);
}

struct BiquadCoefficients
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
};

/** Transposed direct form II. */
class Biquad
{
public:
    void reset() noexcept { s1 = s2 = 0.0f; }

    float process (float x, const BiquadCoefficients& c) noexcept
    {
        const float y = c.b0 * x + s1;
        s1 = flush (c.b1 * x - c.a1 * y + s2);
        s2 = flush (c.b2 * x - c.a2 * y);
        return y;
    }

private:
    /** Ends the decay at -300 dB, so silence never costs denormal arithmetic, whatever the host's CPU flags. */
    static float flush (float v) noexcept { return std::abs (v) < 1.0e-15f ? 0.0f : v; }

    float s1 = 0.0f, s2 = 0.0f;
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

    float preEmphasis (float x) noexcept { return state[0].process (x, active[0]); }

    float antiAlias (float x) noexcept
    {
        for (size_t i = 1; i <= 4; ++i) x = state[i].process (x, active[i]);
        return x;
    }

    /** D/A hold droop, reconstruction filter and de-emphasis. */
    float reconstructAndDeEmphasise (float x) noexcept
    {
        for (size_t i = 5; i < numSections; ++i) x = state[i].process (x, active[i]);
        return x;
    }

private:
    static constexpr size_t numSections = 10; // pre, 4 anti-alias, hold, 3 reconstruction, de-emphasis
    static constexpr int tablePoints = 128;
    struct Set { BiquadCoefficients section[numSections]; };

    static Set design (double clockHz);

    std::vector<Set> table;
    double tableStart = 0.0, tableScale = 1.0, currentClock = 0.0;
    BiquadCoefficients active[numSections];
    Biquad state[numSections];
};
} // namespace rackdelay
