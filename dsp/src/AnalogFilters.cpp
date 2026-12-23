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

/** First-order section with an exact pole and its magnitude matched at DC and one frequency. */
template <typename Target>
BiquadCoefficients designShelf (Target&& target, double poleHz, double fs, double matchHz = 12000.0)
{
    const double a1 = -std::exp (-2.0 * pi * poleHz / fs);
    const double phi = square (std::sin (pi * matchHz / fs));
    const double A0 = square (1.0 + a1), A1 = square (1.0 - a1);
    const double B0 = std::norm (target (0.001)) * A0;
    const double B1 = std::max (0.0, (std::norm (target (matchHz)) * (A0 * (1.0 - phi) + A1 * phi) - B0 * (1.0 - phi)) / phi);
    const double b0 = 0.5 * (std::sqrt (B0) + std::sqrt (B1));
    return toFloat (b0, std::sqrt (B0) - b0, 0.0, a1, 0.0);
}

BiquadCoefficients designHighPass (double cornerHz, double fs)
{
    if (cornerHz <= 0.0)
        return {};
    const double p = std::exp (-2.0 * pi * cornerHz / fs), g = 0.5 * (1.0 + p);
    return toFloat (g, -g, 0.0, -p, 0.0);
}

BiquadCoefficients mix (const BiquadCoefficients& a, const BiquadCoefficients& b, float t) noexcept
{
    const auto m = [t] (float x, float y) { return x + t * (y - x); };
    return { m (a.b0, b.b0), m (a.b1, b.b1), m (a.b2, b.b2), m (a.a1, b.a1), m (a.a2, b.a2) };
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

Complex feedbackNetwork (double hz)
{
    const Complex series = hw::fbVR1 + 1.0 / (1.0 / hw::fbR13 + 1.0 / (hw::fbR12 + 1.0 / (s (hz) * hw::fbC6)));
    return 1.0 / (1.0 / hw::preR16 + s (hz) * hw::preC10) / series;
}

Complex toneStage (int low, int high, double hz)
{
    // First row of the ladder's chain matrix, from IC16-2 through to the virtual ground of IC15-2.
    Complex a = 1.0, b = 0.0;
    const auto series = [&] (Complex z) { b += a * z; };
    const auto shunt = [&] (Complex y) { a += b * y; };

    series (hw::deR91);
    shunt (1.0 / (hw::deR97 + 1.0 / (s (hz) * hw::deC42)));
    for (int i = low - 1; i >= 0; --i)
    {
        series (1.0 / (s (hz) * hw::lowCapacitor[i]));
        if (i > 0)
            shunt (1.0 / hw::lowShunt);
    }
    series (hw::deR94);

    const double c = high > 0 ? hw::highCapacitor[high - 1] : 0.0;
    return 1.0 / (b * (1.0 / hw::deR92 + s (hz) * c));
}

LadderPoles lowFilterPoles (int low)
{
    // The same ladder at low frequencies, where C42 is open and R91 simply adds to R94.
    // Written in x = 1/s, b(x) / R = product of (1 + p x), so the corners come from its roots.
    double a[4] { 1.0 }, b[4] {};
    for (int i = low - 1; i >= 0; --i)
    {
        for (int k = 3; k > 0; --k) b[k] += a[k - 1] / hw::lowCapacitor[i];
        if (i > 0)
            for (int k = 0; k < 4; ++k) a[k] += b[k] / hw::lowShunt;
    }
    const double r = hw::deR91 + hw::deR94;
    for (int k = 0; k < 4; ++k) b[k] += a[k] * r;

    LadderPoles poles;
    for (int n = low; n > 0; --n) // largest corner first: Newton from the right on the reversed polynomial, then deflate
    {
        double p = b[1] / b[0];
        for (int step = 0; step < 100; ++step)
        {
            double value = 0.0, slope = 0.0;
            for (int k = 0; k <= n; ++k) // p^n - (b1/b0) p^(n-1) + (b2/b0) p^(n-2) - ...
            {
                slope = slope * p + value;
                value = value * p + (k % 2 == 0 ? b[k] : -b[k]);
            }
            p -= value / slope;
        }
        poles.hz[low - n] = p / (2.0 * pi);
        for (int k = 1; k < n; ++k) b[k] -= p * b[k - 1];
        b[n] = 0.0;
    }
    return poles;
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
    set.section[i++] = designShelf (circuit::deEmphasis, 1.0 / (2.0 * pi * (hw::deR97 + source) * hw::deC42), fs);
    const double around = hw::fbR12 + 1.0 / (1.0 / hw::fbR13 + 1.0 / hw::fbVR1);
    set.section[i] = designShelf (circuit::feedbackNetwork, 1.0 / (2.0 * pi * around * hw::fbC6), fs);

    for (int k = 1; k < 4; ++k)
    {
        const double corner = 1.0 / (2.0 * pi * hw::deR92 * hw::highCapacitor[k - 1]);
        set.high[k] = designShelf ([corner] (double hz) { return 1.0 / circuit::Complex (1.0, hz / corner); }, corner, fs);
        const auto poles = circuit::lowFilterPoles (k);
        for (int n = 0; n < 3; ++n) set.low[k][n] = designHighPass (poles.hz[n], fs);
    }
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

void AnalogFilterBank::reset() noexcept
{
    for (auto& b : state) b.reset();
    for (auto& b : lowState) b.reset();
    highState.reset();
    snapSwitches();
}

void AnalogFilterBank::setClock (double clockHz) noexcept
{
    if (clockHz == currentClock)
        return;
    currentClock = clockHz;

    const double x = std::clamp ((clockHz - tableStart) * tableScale, 0.0, static_cast<double> (tablePoints - 1));
    const int i = std::min (static_cast<int> (x), tablePoints - 2);
    const auto f = static_cast<float> (x - i);
    const auto& a = table[static_cast<size_t> (i)];
    const auto& b = table[static_cast<size_t> (i) + 1];

    for (size_t k = 0; k < numSections; ++k) active.section[k] = mix (a.section[k], b.section[k], f);
    for (size_t k = 1; k < 4; ++k)
    {
        active.high[k] = mix (a.high[k], b.high[k], f);
        for (size_t n = 0; n < 3; ++n) active.low[k][n] = mix (a.low[k][n], b.low[k][n], f);
    }
    updateSwitched();
}

void AnalogFilterBank::setSwitches (int low, int high) noexcept
{
    lowSwitch.requested = std::clamp (low, 0, 3);
    highSwitch.requested = std::clamp (high, 0, 3);
}

void AnalogFilterBank::snapSwitches() noexcept
{
    for (auto* s : { &lowSwitch, &highSwitch })
    {
        s->current = s->next = s->requested;
        s->step = 0;
    }
    lowMix = highMix = 0.0f;
    updateSwitched();
}

float AnalogFilterBank::PanelSwitch::advance() noexcept
{
    if (step == 0)
    {
        if (requested == current)
            return 0.0f;
        next = requested;
    }
    if (++step == length)
    {
        current = next;
        step = 0;
        return 0.0f;
    }
    return static_cast<float> (step) / static_cast<float> (length);
}

void AnalogFilterBank::moveSwitches() noexcept
{
    lowMix = lowSwitch.advance();
    highMix = highSwitch.advance();
    updateSwitched();
}

void AnalogFilterBank::updateSwitched() noexcept
{
    activeHigh = mix (active.high[highSwitch.current], active.high[highSwitch.next], highMix);
    for (size_t n = 0; n < 3; ++n)
        activeLow[n] = mix (active.low[lowSwitch.current][n], active.low[lowSwitch.next][n], lowMix);
}
} // namespace rackdelay
