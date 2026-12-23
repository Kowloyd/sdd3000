// Phase 4: feedback, HIGH and LOW, both INV switches, HOLD.
#include "TestHarness.h"
#include "rackdelay/DelayEngine.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <random>

using namespace rackdelay;

namespace
{
constexpr double pi = 3.14159265358979323846, fs = 48000.0;
double db (double r) { return 20.0 * std::log10 (std::max (r, 1.0e-12)); }
using Audio = std::vector<float>;
Audio silence (double seconds) { return Audio (static_cast<size_t> (std::lround (fs * seconds)), 0.0f); }

struct Unit
{
    explicit Unit (EngineParameters q) : p (q) { e.setParameters (p); e.prepare (fs); }
    Audio run (Audio x) { e.setParameters (p); for (size_t i = 0; i < x.size(); i += 512) e.process (&x[i], &x[i], static_cast<int> (std::min<size_t> (512, x.size() - i))); return x; }
    EngineParameters p; DelayEngine e;
};

EngineParameters wet (double ms, float knob = 0.0f) { EngineParameters p; p.balance = 1.0f; p.delayMs = ms; p.feedback = knob; return p; }

/** Hann-shaped tone burst, starting at `at` seconds. */
void addBurst (Audio& x, double hz, double at, double length, float amp)
{
    const auto from = static_cast<size_t> (at * fs), n = static_cast<size_t> (length * fs);
    for (size_t i = 0; i < n && from + i < x.size(); ++i)
    {
        const double t = static_cast<double> (i) / fs;
        x[from + i] += amp * static_cast<float> (std::sin (2.0 * pi * hz * t) * (0.5 - 0.5 * std::cos (2.0 * pi * static_cast<double> (i) / static_cast<double> (n))));
    }
}

double amplitude (const Audio& y, double hz, size_t from, size_t n)
{
    std::complex<double> sum = 0;
    for (size_t i = 0; i < n; ++i) sum += static_cast<double> (y[from + i]) * (1.0 - std::cos (2.0 * pi * static_cast<double> (i) / static_cast<double> (n))) * std::polar (1.0, -2.0 * pi * hz * static_cast<double> (i) / fs);
    return 2.0 * std::abs (sum) / static_cast<double> (n);
}
double rms (const Audio& y, double from, double to)
{
    double s = 0; const auto a = static_cast<size_t> (from * fs), b = static_cast<size_t> (to * fs);
    for (size_t i = a; i < b; ++i) s += static_cast<double> (y[i]) * y[i];
    return std::sqrt (s / static_cast<double> (b - a));
}
double steepest (const Audio& y, double from, double to)
{
    double m = 0; for (auto i = static_cast<size_t> (from * fs); i + 1 < static_cast<size_t> (to * fs); ++i) m = std::max (m, static_cast<double> (std::abs (y[i + 1] - y[i])));
    return m;
}

double loopGain (double hz, double knob)
{
    const double u = pi * hz / 64000.0;
    return 0.1 * knob * std::abs (circuit::feedbackNetwork (hz) * circuit::antiAlias (hz) * circuit::reconstruction (hz) * circuit::deEmphasis (hz))
           * hw::converterDriveGain * hw::adcBufferGain / hw::rangeDivider * std::sin (u) / u;
}
}

TEST ("LOW and HIGH follow the circuit, and agree with the labels and the published graph")
{
    double worst = 0; const double lowLabel[] { 125, 250, 500 };
    const auto response = [] (int low, int high, double hz)
    {
        auto p = wet (5.0); p.lowFilter = low; p.highFilter = high; Unit u (p); auto x = silence (1.2);
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.1f * static_cast<float> (std::sin (2.0 * pi * hz * static_cast<double> (i) / fs));
        return amplitude (u.run (x), hz, 9600, 48000) / 0.1;
    };
    for (int k = 1; k < 4; ++k)
        for (double hz : { 40.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 15000.0 })
        {
            const double base = response (0, 0, hz);
            const double low = db (response (k, 0, hz) / base) - db (std::abs (circuit::toneStage (k, 0, hz) / circuit::toneStage (0, 0, hz)));
            const double high = db (response (0, k, hz) / base) - db (std::abs (circuit::toneStage (0, k, hz) / circuit::toneStage (0, 0, hz)));
            worst = std::max ({ worst, std::abs (low), std::abs (high) });
            CHECK (std::abs (low) < 0.4 && std::abs (high) < 0.4, "position %d, %.0f Hz: LOW %.2f dB, HIGH %.2f dB off", k, hz, low, high);
        }
    std::printf ("  worst deviation from the circuit: %.2f dB\n", worst);

    for (int k = 1; k < 4; ++k)
    {
        const auto relative = [k] (double hz) { return db (std::abs (circuit::toneStage (k, 0, hz) / circuit::toneStage (0, 0, hz))); };
        double hz = 20.0; while (relative (hz) < -3.01) hz *= 1.001;
        CHECK (std::abs (hz / lowLabel[k - 1] - 1.0) < 0.15, "LOW %.0f is really %.0f Hz", lowLabel[k - 1], hz);
        const double at20 = relative (20.0), graph[] { -16.0, -22.0, -32.0 };
        CHECK (std::abs (at20 - graph[k - 1]) < 2.5, "LOW %.0f at 20 Hz: %.1f dB, graph about %.0f", lowLabel[k - 1], at20, graph[k - 1]);
        const double at17k = db (response (0, k, 17000.0) / response (0, 0, 1000.0)), graphHigh[] { -13.0, -17.5, -23.0 };
        CHECK (std::abs (at17k - graphHigh[k - 1]) < 1.5, "HIGH position %d at 17 kHz: %.1f dB, graph about %.1f", k, at17k, graphHigh[k - 1]);
        std::printf ("  LOW %.0f: -3 dB at %.0f Hz, %.1f dB at 20 Hz. HIGH position %d: %.1f dB at 17 kHz\n", lowLabel[k - 1], hz, at20, k, at17k);
    }
}

TEST ("each repeat is weaker by exactly the circuit's loop gain")
{
    for (double hz : { 200.0, 1000.0, 5000.0 })
    {
        Unit u (wet (200.0, 5.0f)); auto x = silence (1.4); addBurst (x, hz, 0.0, 0.1, 0.1f); const auto y = u.run (x);
        const auto first = static_cast<size_t> (0.2 * fs) + static_cast<size_t> (u.e.getLatencySamples()) - 200;
        for (size_t k = 1; k < 4; ++k)
        {
            const double measured = db (amplitude (y, hz, first + k * 9600, 6000) / amplitude (y, hz, first + (k - 1) * 9600, 6000));
            CHECK (std::abs (measured - db (loopGain (hz, 5.0))) < 0.3, "%.0f Hz, repeat %zu: %.2f dB, circuit %.2f", hz, k + 1, measured, db (loopGain (hz, 5.0)));
        }
    }
}

TEST ("oscillation begins at about FEEDBACK 7, as the owner's manual says")
{
    const auto grows = [] (float knob)
    {
        auto p = wet (100.0, knob); p.converter = ConverterMode::clean; Unit u (p); auto x = silence (16.0);
        std::mt19937 rng (5); std::uniform_real_distribution<float> d (-0.02f, 0.02f); for (size_t i = 0; i < 4800; ++i) x[i] = d (rng);
        const auto y = u.run (x); return rms (y, 15.0, 16.0) > rms (y, 8.0, 9.0);
    };
    float low = 5.0f, high = 9.0f; for (int i = 0; i < 7; ++i) { const float mid = 0.5f * (low + high); (grows (mid) ? high : low) = mid; }
    CHECK (std::abs (low - 7.0f) < 0.25f, "onset at %.2f", low); std::printf ("  onset at %.2f\n", low);
}

TEST ("FEEDBACK 10 is loud but bounded, at every delay and polarity")
{
    for (double ms : { 0.0, 1.0, 3.0, 50.0, 1023.0 })
        for (bool inverted : { false, true })
        {
            auto p = wet (ms, 10.0f); p.feedbackInvert = inverted; Unit u (p); auto x = silence (20.0); addBurst (x, 400.0, 0.0, 0.2, 0.5f); const auto y = u.run (x);
            double peak = 0, mean = 0; bool finite = true;
            for (size_t i = 0; i < y.size(); ++i) { finite = finite && std::isfinite (y[i]); peak = std::max (peak, static_cast<double> (std::abs (y[i]))); if (i >= y.size() - 98208) mean += y[i] / 98208.0; }
            CHECK (finite && peak < 1.0, "%.0f ms: peak %.2f", ms, peak);
            CHECK (rms (y, 18.0, 20.0) > 0.05, "%.0f ms, inverted %d: oscillation died, rms %.4f", ms, inverted, rms (y, 18.0, 20.0));
            CHECK (std::abs (mean) < 0.05, "%.0f ms: DC offset %.3f", ms, mean);
        }
}

TEST ("both INV switches do what the manual says, and only that")
{
    auto x = silence (0.8); addBurst (x, 500.0, 0.0, 0.05, 0.1f);
    auto p = wet (100.0, 5.0f); const auto plain = Unit (p).run (x);
    p.feedbackInvert = true; const auto loop = Unit (p).run (x);
    p.feedbackInvert = false; p.outputInvert = true; const auto output = Unit (p).run (x);
    double e1 = 0, e2 = 0, all = 0; const size_t second = 9600 + 100;
    for (size_t i = 0; i < 4800 + 3000; ++i) e1 = std::max (e1, static_cast<double> (std::abs (loop[i] - plain[i])));
    for (size_t i = second; i < second + 4000; ++i) e2 = std::max (e2, static_cast<double> (std::abs (loop[i] + plain[i])));
    for (size_t i = 0; i < x.size(); ++i) all = std::max (all, static_cast<double> (std::abs (output[i] + plain[i])));
    CHECK (e1 < 1.0e-5, "loop INV changed the first repeat by %.6f", e1);
    CHECK (e2 < 2.0e-3, "loop INV did not flip the second repeat: %.5f", e2);
    CHECK (all < 1.0e-5, "output INV is not a pure polarity flip: %.6f", all);
    p.feedback = 0.0f; p.outputInvert = false; const auto a = Unit (p).run (x); p.feedbackInvert = true; CHECK (Unit (p).run (x) == a, "loop INV acts at FEEDBACK 0");
}

TEST ("the feedback loop adds no hidden delay")
{
    // Distance from first to second repeat must grow one-for-one with the setting, down to 1 ms.
    const auto spacing = [] (double ms)
    {
        auto p = wet (ms, 5.0f); p.converter = ConverterMode::clean; Unit u (p); Audio x (16384, 0.0f); x[0] = 0.2f; const auto y = u.run (x);
        p.feedback = 0.0f; Unit v (p); const auto z = v.run (x);
        std::complex<double> Y1 = 0, Z1 = 0, Y2 = 0, Z2 = 0; const double f1 = 390.0, f2 = 410.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = static_cast<double> (i) / fs; Y1 += static_cast<double> (y[i]) * std::polar (1.0, -2 * pi * f1 * t); Z1 += static_cast<double> (z[i]) * std::polar (1.0, -2 * pi * f1 * t);
            Y2 += static_cast<double> (y[i]) * std::polar (1.0, -2 * pi * f2 * t); Z2 += static_cast<double> (z[i]) * std::polar (1.0, -2 * pi * f2 * t);
        }
        const auto L1 = 1.0 - Z1 / Y1, L2 = 1.0 - Z2 / Y2; // closed loop Y = Z / (1 - L)
        return -std::arg (L2 / L1) / (2 * pi * (f2 - f1)) * 1000.0;
    };
    const double d1 = spacing (1.0), d3 = spacing (3.0), d20 = spacing (20.0);
    CHECK (std::abs (d3 - d1 - 2.0) < 0.003 && std::abs (d20 - d3 - 17.0) < 0.003, "loop delays %.4f, %.4f, %.4f ms", d1, d3, d20);
    std::printf ("  loop delay at 1, 3, 20 ms: %.3f, %.3f, %.3f ms (the excess is the modelled filters)\n", d1, d3, d20);
}

TEST ("HOLD loops 1.023 s forever without any loss, ignores new input, and releases cleanly")
{
    auto p = wet (300.0, 4.0f); Unit u (p); auto phrase = silence (1.5); for (int i = 0; i < 12; ++i) addBurst (phrase, 300.0 + 70.0 * i, 0.1 * i + 0.2, 0.15, 0.15f);
    u.run (phrase); u.p.hold = true; auto noise = silence (1.023 * 40); addBurst (noise, 3000.0, 3.0, 30.0, 0.3f);
    const auto y = u.run (noise); const size_t loop = 49104; CHECK (y.size() == 40 * loop, "test signal is %zu samples", y.size()); double drift = 0, level = rms (y, 2.0, 3.0); // 1023 ms is exactly 49104 samples at 48 kHz
    for (size_t i = 0; i < loop; ++i) drift = std::max (drift, static_cast<double> (std::abs (y[2 * loop + i] - y[39 * loop + i])));
    CHECK (level > 0.01, "nothing is looping: %.5f", level); CHECK (drift < 1.0e-6, "pass 40 differs from pass 3 by %.8f", drift);


    // Changing DELAY TIME and FEEDBACK while holding must do nothing.
    u.p.delayMs = 20.0; u.p.feedback = 10.0f; const auto frozen = u.run (silence (1.023)); double moved = 0;
    for (size_t i = 0; i < loop; ++i) moved = std::max (moved, static_cast<double> (std::abs (frozen[i] - y[39 * loop + i])));
    CHECK (moved < 1.0e-6, "frozen controls changed the loop by %.7f", moved);

    u.p.delayMs = 300.0; u.p.feedback = 0.0f; u.p.hold = false; auto x = silence (2.0); addBurst (x, 900.0, 1.0, 0.1, 0.2f); const auto after = u.run (x);
    CHECK (rms (after, 0.5, 1.0) < 1.0e-3, "the loop is still audible after release: %.5f", rms (after, 0.5, 1.0)); CHECK (rms (after, 1.3, 1.4) > 0.02, "no new echo after release");
}

TEST ("HOLD has no click at the press, the seam or the release")
{
    // A steady tone that does not fit the loop length: a hard switch would jump at every seam.
    const double hz = 313.7; const auto tone = [hz] (double from, double seconds) { auto x = silence (seconds); for (size_t i = 0; i < x.size(); ++i) x[i] = 0.2f * static_cast<float> (std::sin (2.0 * pi * hz * (static_cast<double> (i) / fs + from))); return x; };
    Unit u (wet (250.0)); const auto before = u.run (tone (0.0, 2.0)); u.p.hold = true; auto y = u.run (tone (2.0, 4.0)); u.p.hold = false; const auto z = u.run (tone (6.0, 2.0)); y.insert (y.end(), z.begin(), z.end());
    const double reference = steepest (before, 1.0, 2.0); CHECK (steepest (y, 0.0, 6.0) < reference * 1.35, "largest step %.4f, plain tone %.4f", steepest (y, 0.0, 6.0), reference);
}

TEST ("moving any Phase 4 control under a tone does not click")
{
    Unit u (wet (30.0, 3.0f)); auto x = silence (0.2); const auto fill = [&x] (double at) { for (size_t i = 0; i < x.size(); ++i) x[i] = 0.1f * static_cast<float> (std::sin (2.0 * pi * 150.0 * (static_cast<double> (i) / fs + at))); };
    double at = 0, worst = 0; const auto step = [&] { fill (at); at += 0.2; const auto y = u.run (x); worst = std::max (worst, steepest (y, 0.0, 0.2)); };
    step(); step(); worst = 0;
    for (int k = 0; k < 24; ++k) { u.p.lowFilter = k % 4; u.p.highFilter = (k / 2) % 4; u.p.feedback = static_cast<float> (k % 5); u.p.feedbackInvert = k % 3 == 0; u.p.outputInvert = k % 4 == 1; step(); }
    CHECK (worst < 0.012, "largest step %.4f; the tone alone reaches about 0.004", worst); std::printf ("  largest step %.4f\n", worst);
}
