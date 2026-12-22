#include "rackdelay/AnalogFilters.h"
#include <algorithm>
#include <cmath>

namespace rackdelay
{
namespace
{
constexpr double pi = 3.14159265358979323846;
circuit::Complex s (double hz) { return { 0.0, 2.0 * pi * hz }; }
double square (double x) { return x * x; }

BiquadCoefficients toFloat (double b0, double b1, double b2, double a1, double a2)
{
    return { static_cast<float> (b0), static_cast<float> (b1), static_cast<float> (b2), static_cast<float> (a1), static_cast<float> (a2) };
}

/** Second-order low-pass with exact pole positions and its magnitude matched at DC and at
    resonance (M. Vicanek's "matched second order" method). Unlike the bilinear transform
    it does not squeeze the response near Nyquist, which matters with 17 kHz poles.       */
BiquadCoefficients designSallenKey (const hw::SallenKey& c, double fs)
{
    const double w0 = 1.0 / (c.r * std::sqrt (c.cFeedback * c.cGround) * fs);
    const double Q = 0.5 * std::sqrt (c.cFeedback / c.cGround);
    const double q = 0.5 / Q; // always below 1 for these parts
    const double a1 = -2.0 * std::exp (-q * w0) * std::cos (std::sqrt (1.0 - q * q) * w0);
    const double a2 = std::exp (-2.0 * q * w0);

    const double p1 = square (std::sin (0.5 * w0)), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
    const double A0 = square (1.0 + a1 + a2), A1 = square (1.0 - a1 + a2), A2 = -4.0 * a2;
    const double atResonance = (A0 * p0 + A1 * p1 + A2 * p2) * Q * Q;
    const double B1 = std::max (0.0, (atResonance - A0 * p0) / p1);
    const double b0 = 0.5 * (std::sqrt (A0) + std::sqrt (B1));
    return toFloat (b0, std::sqrt (A0) - b0, 0.0, a1, a2);
}

/** First-order shelf with an exact pole and its magnitude matched at DC and one frequency. */
BiquadCoefficients designShelf (circuit::Complex (*target) (double), double poleHz, double fs)
{
    const double matchHz = 12000.0;
    const double a1 = -std::exp (-2.0 * pi * poleHz / fs);
    const double phi = square (std::sin (pi * matchHz / fs));
    const double A0 = square (1.0 + a1), A1 = square (1.0 - a1);
    const double B0 = std::norm (target (0.001)) * A0;
    const double B1 = std::max (0.0, (std::norm (target (matchHz)) * (A0 * (1.0 - phi) + A1 * phi) - B0 * (1.0 - phi)) / phi);
    const double b0 = 0.5 * (std::sqrt (B0) + std::sqrt (B1));
    return toFloat (b0, std::sqrt (B0) - b0, 0.0, a1, 0.0);
}

/** The D/A holds each value for one clock, which rolls off as sin(x)/x. The output resampler
    has no hold of its own, so a symmetric 3-tap filter supplies it, matched at 14 kHz.
    It delays by one tick where the real hold delays by half a tick.                     */
BiquadCoefficients designHold (double fs)
{
    const double x = pi * 14000.0 / fs;
    const double a = (1.0 - std::sin (x) / x) / (2.0 * (1.0 - std::cos (2.0 * x)));
    return toFloat (a, 1.0 - 2.0 * a, a, 0.0, 0.0);
}
}

namespace circuit
{
Complex preEmphasis (double hz)
{
    const Complex feedback = 1.0 / (1.0 / hw::preR16 + s (hz) * hw::preC10);
    return feedback * (1.0 / hw::preR14 + 1.0 / (hw::preR15 + 1.0 / (s (hz) * hw::preC9)));
}

Complex deEmphasis (double hz)
{
    const Complex shunt = 1.0 / (1.0 / (hw::deR97 + 1.0 / (s (hz) * hw::deC42)) + 1.0 / hw::deR94);
    return shunt / (hw::deR91 + shunt) * (hw::deR92 / hw::deR94);
}

Complex sallenKey (const hw::SallenKey& c, double hz)
{
    return 1.0 / (1.0 + s (hz) * (2.0 * c.r * c.cGround) + s (hz) * s (hz) * (c.r * c.r * c.cFeedback * c.cGround));
}

Complex antiAlias (double hz) { Complex h = 1.0; for (auto& c : hw::antiAlias) h *= sallenKey (c, hz); return h; }
Complex reconstruction (double hz) { Complex h = 1.0; for (auto& c : hw::reconstruction) h *= sallenKey (c, hz); return h; }
}

AnalogFilterBank::Set AnalogFilterBank::design (double fs)
{
    Set set;
    size_t i = 0;
    set.section[i++] = designShelf (circuit::preEmphasis, 1.0 / (2.0 * pi * hw::preR15 * hw::preC9), fs);
    for (auto& c : hw::antiAlias) set.section[i++] = designSallenKey (c, fs);
    set.section[i++] = designHold (fs);
    for (auto& c : hw::reconstruction) set.section[i++] = designSallenKey (c, fs);
    const double source = 1.0 / (1.0 / hw::deR91 + 1.0 / hw::deR94);
    set.section[i] = designShelf (circuit::deEmphasis, 1.0 / (2.0 * pi * (hw::deR97 + source) * hw::deC42), fs);
    return set;
}

void AnalogFilterBank::prepare (const ClockCalibration& clock)
{
    tableStart = clock.lowerLimitHz();
    const double span = clock.upperLimitHz() - tableStart;
    tableScale = (tablePoints - 1) / span;
    table.resize (static_cast<size_t> (tablePoints));
    for (int i = 0; i < tablePoints; ++i)
        table[static_cast<size_t> (i)] = design (tableStart + span * i / (tablePoints - 1));

    currentClock = 0.0;
    setClock (clock.nominalHz);
    reset();
}

void AnalogFilterBank::reset() noexcept { for (auto& b : state) b.reset(); }

void AnalogFilterBank::setClock (double clockHz) noexcept
{
    if (clockHz == currentClock)
        return;
    currentClock = clockHz;

    const double x = std::clamp ((clockHz - tableStart) * tableScale, 0.0, static_cast<double> (tablePoints - 1));
    const int i = std::min (static_cast<int> (x), tablePoints - 2);
    const auto f = static_cast<float> (x - i);
    const auto mix = [f] (float a, float b) { return a + f * (b - a); };

    for (size_t k = 0; k < numSections; ++k)
    {
        const auto& a = table[static_cast<size_t> (i)].section[k];
        const auto& b = table[static_cast<size_t> (i) + 1].section[k];
        active[k] = { mix (a.b0, b.b0), mix (a.b1, b.b1), mix (a.b2, b.b2), mix (a.a1, b.a1), mix (a.a2, b.a2) };
    }
}
} // namespace rackdelay
