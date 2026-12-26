// Phase 5: the four modulation sources, against the service manual's adjustment procedure.
#include "TestHarness.h"
#include "rackdelay/DelayEngine.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

using namespace rackdelay;

namespace
{
constexpr double pi = 3.14159265358979323846, fs = 48000.0;
using Audio = std::vector<float>;
size_t at (double seconds) { return static_cast<size_t> (std::lround (seconds * fs)); }

std::vector<double> clockTrace (Waveform w, float intensity, float frequency, double seconds, const Audio& volts = {})
{
    ModulationEngine m; m.set ({ w, intensity, frequency }); m.prepare (fs, {}); std::vector<double> c (at (seconds));
    for (size_t i = 0; i < c.size(); ++i) c[i] = m.next (i < volts.size() ? volts[i] : 0.0f);
    return c;
}
/** Control voltage at IC24 pin 1: 2 V at 40 kHz, 4 V at 78 kHz. */
double pinVolts (double clock) { return 2.0 + 2.0 * (clock - 40000.0) / 38000.0; }

Audio run (EngineParameters p, Audio x) { DelayEngine e; e.setParameters (p); e.prepare (fs); e.process (x.data(), x.data(), static_cast<int> (x.size())); return x; }
Audio tone (double hz, double seconds, float amp = 0.1f) { Audio x (at (seconds)); for (size_t i = 0; i < x.size(); ++i) x[i] = amp * static_cast<float> (std::sin (2.0 * pi * hz * static_cast<double> (i) / fs)); return x; }
EngineParameters wet (double ms, ModulationSettings m) { EngineParameters p; p.balance = 1.0f; p.delayMs = ms; p.modulation = m; return p; }

/** Frequency from rising zero crossings, one value per cycle. */
std::vector<double> pitch (const Audio& y, size_t from)
{
    std::vector<double> f; double last = -1;
    for (size_t i = from; i + 1 < y.size(); ++i) if (y[i] < 0.0f && y[i + 1] >= 0.0f)
    {
        const double t = static_cast<double> (i) + y[i] / static_cast<double> (y[i] - y[i + 1]); if (last >= 0) f.push_back (fs / (t - last)); last = t;
    }
    return f;
}
}

TEST ("INTENSITY 0 leaves the clock exactly at 64 kHz")
{
    for (auto w : { Waveform::triangle, Waveform::square, Waveform::random, Waveform::envelope })
        for (double c : clockTrace (w, 0.0f, 10.0f, 0.2, tone (100.0, 0.2, 3.0f))) if (c != 64000.0) { CHECK (false, "clock %.3f", c); return; }
}

TEST ("square at INTENSITY 10 reads 78 and 40 kHz, with the service manual's LFO rates")
{
    const auto c = clockTrace (Waveform::square, 10.0f, 10.0f, 1.0); const auto [lo, hi] = std::minmax_element (c.begin(), c.end());
    CHECK (std::abs (*hi - 78000.0) < 1.0 && std::abs (*lo - 40000.0) < 1.0, "%.0f to %.0f Hz", *lo, *hi);
    int cycles = 0; for (size_t i = 1; i < c.size(); ++i) cycles += c[i] > c[i - 1] ? 1 : 0; CHECK (cycles >= 15 && cycles <= 16, "%d cycles per second at 10, manual 16", cycles);
    const auto s = clockTrace (Waveform::square, 10.0f, 0.0f, 21.0); std::vector<size_t> rises; for (size_t i = 1; i < s.size(); ++i) if (s[i] > s[i - 1]) rises.push_back (i);
    CHECK (rises.size() == 2 && std::abs (static_cast<double> (rises[1] - rises[0]) / fs - 10.0) < 0.01, "period at 0 is wrong, manual 10 s");
}

TEST ("triangle has the sharp top and rounded bottom of the manual's Fig. 3")
{
    const auto c = clockTrace (Waveform::triangle, 10.0f, 5.0f, 3.0); const double period = fs / ModulationEngine::rateHz (5.0);
    const auto top = static_cast<size_t> (std::max_element (c.begin(), c.end()) - c.begin()), bottom = static_cast<size_t> (std::min_element (c.begin() + static_cast<long> (period / 2), c.end()) - c.begin());
    const auto near = static_cast<size_t> (period * 0.05); const double dropAtTop = c[top] - c[top + near], riseAtBottom = c[bottom + near] - c[bottom];
    CHECK (pinVolts (c[top]) > 3.99 && pinVolts (c[bottom]) < 2.01, "%.2f to %.2f V", pinVolts (c[bottom]), pinVolts (c[top]));
    CHECK (dropAtTop > 4.0 * riseAtBottom, "top %.0f Hz, bottom %.0f Hz over 5 %% of a cycle", dropAtTop, riseAtBottom);
}

TEST ("envelope follows the manual's Fig. 4: about 4 V after a 100 ms burst, 2.5 V two seconds later")
{
    const auto burst = tone (1000.0, 0.1, 3.0f); const auto c = clockTrace (Waveform::envelope, 10.0f, 0.0f, 3.0, burst); const double peak = pinVolts (*std::max_element (c.begin(), c.end())), later = pinVolts (c[at (2.1)]);
    CHECK (peak > 3.6 && peak <= 4.0, "peak %.2f V", peak); CHECK (std::abs (later - 2.5) < 0.15, "%.2f V after 2 s", later); CHECK (pinVolts (c[0]) < 2.05, "rest %.2f V", pinVolts (c[0]));
    std::printf ("  peak %.2f V, after 2 s %.2f V\n", peak, later);
    const auto quiet = clockTrace (Waveform::envelope, 10.0f, 0.0f, 0.3, tone (1000.0, 0.3, 0.5f)); CHECK (*std::max_element (quiet.begin(), quiet.end()) < c[at (0.09)] - 8000.0, "not touch sensitive");
}

TEST ("random changes once per cycle, stays in range and repeats after reset")
{
    const auto a = clockTrace (Waveform::random, 10.0f, 4.0f, 20.0), b = clockTrace (Waveform::random, 10.0f, 4.0f, 20.0); CHECK (a == b, "two identical runs differ");
    const auto [lo, hi] = std::minmax_element (a.begin(), a.end()); CHECK (*lo >= 40000.0 && *hi <= 78000.0 && *hi - *lo > 12000.0, "%.0f to %.0f Hz", *lo, *hi);
    double step = 0; for (size_t i = 1; i < a.size(); ++i) step = std::max (step, std::abs (a[i] - a[i - 1])); CHECK (step < 10.0, "not smoothed: %.1f Hz jump", step);
}

TEST ("real echoes land at 0.82x and 1.6x the displayed time")
{
    auto p = wet (300.0, { Waveform::square, 10.0f, 0.0f }); Audio x (at (8.0), 0.0f); x[at (1.0)] = 0.5f; x[at (6.0)] = 0.5f; const auto y = run (p, x); // fast for 5 s, then slow
    DelayEngine e; e.prepare (fs); const double fixed = e.getLatencySamples() + 0.00005 * fs;
    const auto peakAfter = [&] (double from, double to) { return static_cast<double> (std::max_element (y.begin() + static_cast<long> (at (from)), y.begin() + static_cast<long> (at (to))) - y.begin()); };
    const double fast = (peakAfter (1.1, 1.6) - static_cast<double> (at (1.0)) - fixed) * 1000.0 / fs, slow = (peakAfter (6.1, 7.0) - static_cast<double> (at (6.0)) - fixed) * 1000.0 / fs;
    CHECK (std::abs (fast - 300.0 * 64.0 / 78.0) < 0.2 && std::abs (slow - 480.0) < 0.2, "%.2f and %.2f ms", fast, slow); std::printf ("  300 ms becomes %.1f and %.1f ms\n", fast, slow);
}

TEST ("vibrato bends pitch by the amount the clock sweep predicts")
{
    // Output pitch / input pitch = clock now / clock when the sample was stored.
    const ModulationSettings m { Waveform::triangle, 6.0f, 7.6f }; const double ms = 6.0; const auto y = run (wet (ms, m), tone (1000.0, 2.0)); const auto f = pitch (y, 24000);
    const auto c = clockTrace (m.waveform, m.intensity, m.frequency, 2.0); double predicted = 0;
    for (size_t i = 24000; i < c.size(); ++i) { double words = 0; size_t j = i; while (words < ms * 64.0) words += c[j--] / fs; predicted = std::max (predicted, c[i] / c[j]); }
    const double highest = *std::max_element (f.begin(), f.end()) / 1000.0;
    CHECK (std::abs (highest - predicted) < 0.002, "highest %.4f, predicted %.4f", highest, predicted); std::printf ("  up to %.0f cents sharp\n", 1200.0 * std::log2 (highest));
    float peak = 0; for (size_t i = 24000; i < y.size(); ++i) peak = std::max (peak, std::abs (y[i])); CHECK (std::abs (peak - 0.1f) < 0.006f, "level wobbles to %.4f", static_cast<double> (peak));
}

TEST ("both stereo channels share one clock")
{
    const auto left = tone (330.0, 2.0, 0.3f); Audio l = left, r = left, quiet (left.size(), 0.0f); for (size_t i = 0; i < quiet.size(); ++i) quiet[i] = left[i] * 0.01f;
    auto p = wet (8.0, { Waveform::envelope, 10.0f, 0.0f }); DelayEngine e; e.setParameters (p); e.prepare (fs); float* pair[] { l.data(), r.data() }; e.process (pair, 2, 2, static_cast<int> (l.size()));
    CHECK (l == r, "identical channels diverged"); CHECK (l == run (p, left), "stereo differs from the mono unit");
    l = left; r = quiet; p.converter = ConverterMode::clean; DelayEngine u; u.setParameters (p); u.prepare (fs); float* mixed[] { l.data(), r.data() }; u.process (mixed, 2, 2, static_cast<int> (l.size()));
    double worst = 0; for (size_t i = 0; i < l.size(); ++i) worst = std::max (worst, static_cast<double> (std::abs (l[i] * 0.01f - r[i]))); CHECK (worst < 1.0e-5, "a quiet channel is delayed differently: %.6f", worst);
}

TEST ("deep flanging with high feedback stays stable, also over HOLD")
{
    for (auto w : { Waveform::triangle, Waveform::square, Waveform::random, Waveform::envelope })
        for (float knob : { 0.0f, 5.0f, 10.0f })
        {
            auto p = wet (3.0, { w, 10.0f, knob }); p.feedback = 6.5f; p.balance = 0.52f; DelayEngine e; e.setParameters (p); e.prepare (fs); auto x = tone (220.0, 4.0, 0.2f); std::fill (x.begin() + 96000, x.end(), 0.0f);
            e.process (x.data(), x.data(), 96000); p.hold = knob == 5.0f; e.setParameters (p); e.process (x.data() + 96000, x.data() + 96000, 96000); float peak = 0, end = 0; bool finite = true;
            for (size_t i = 0; i < x.size(); ++i) { finite = finite && std::isfinite (x[i]); peak = std::max (peak, std::abs (x[i])); if (i > 180000) end = std::max (end, std::abs (x[i])); }
            CHECK (finite && peak < 1.0f, "wave %d knob %.0f: peak %.2f", static_cast<int> (w), static_cast<double> (knob), static_cast<double> (peak)); if (! p.hold) CHECK (end < 0.01f, "does not decay: %.4f", static_cast<double> (end));
        }
}

TEST ("cost of stereo with full modulation")
{
    auto p = wet (20.0, { Waveform::triangle, 10.0f, 8.0f }); p.feedback = 5.0f; DelayEngine e; e.setParameters (p); e.prepare (fs); auto l = tone (300.0, 10.0), r = l; float* pair[] { l.data(), r.data() }; const auto t = std::chrono::steady_clock::now();
    e.process (pair, 2, 2, static_cast<int> (l.size())); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count(); CHECK (s < 5.0, "%.1f s for 10 s of audio", s); std::printf ("  stereo at 48 kHz: %.1f %% of one core on this machine\n", s * 10.0);
}

TEST ("a square wave switches the pitch without a click")
{
    // The clock jumps from 40 to 78 kHz at once. The output may only become steeper, never jump.
    for (int low : { 0, 3 })
        for (int high : { 0, 3 })
        {
            auto p = wet (100.0, { Waveform::square, 10.0f, 5.4f }); p.lowFilter = low; p.highFilter = high; const auto y = run (p, tone (100.0, 3.0)); double steepest = 0;
            for (size_t i = 30000; i + 1 < y.size(); ++i) steepest = std::max (steepest, static_cast<double> (std::abs (y[i + 1] - y[i])));
            const double sine = 0.1 * 2.0 * pi * 100.0 / fs * 1.95; CHECK (steepest < sine * 1.5, "LOW %d HIGH %d: step %.4f, the tone alone reaches %.4f", low, high, steepest, sine);
        }
}
