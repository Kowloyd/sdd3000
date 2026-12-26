#include "TestHarness.h"
#include "rackdelay/DelayEngine.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <limits>
#include <random>

using namespace rackdelay;

extern std::atomic<long> allocations; // AllocationCounter.cpp

namespace
{
constexpr double pi = 3.14159265358979323846;
const std::vector<double> rates { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };

/** Bridge and memory alone, without the analogue stages, to test timing and resampling purity. */
struct BarePath
{
    BarePath (double fs, double ms, double clockHz, const ClockCalibration& c = {}) : clock (clockHz)
    {
        bridge.prepare (fs, c); memory.setDelayWordsImmediately (static_cast<int> (std::lround (ms * hw::wordsPerMs)));
    }
    void process (const float* in, float* out, int n) noexcept
    {
        for (int i = 0; i < n; ++i) out[i] = bridge.process (in[i], clock, [this] (float s) noexcept { return memory.tick (s); });
    }
    int getLatencySamples() const { return bridge.getLatencySamples(); }
    ClockDomainBridge bridge; DelayMemory memory; double clock;
};

constexpr double nominalClockHz = ClockCalibration {}.nominalHz;

DelayEngine makeEngine (double fs, double ms, float balance = 1.0f)
{
    DelayEngine e;
    EngineParameters p;
    p.delayMs = ms; p.balance = balance;
    e.setParameters (p);
    e.prepare (fs);
    return e;
}

template <typename Processor>
std::vector<float> render (Processor& e, std::vector<float> x, int block = 256)
{
    for (size_t i = 0; i < x.size(); i += static_cast<size_t> (block))
        e.process (&x[i], &x[i], static_cast<int> (std::min (x.size() - i, static_cast<size_t> (block))));
    return x;
}

std::vector<float> sine (double fs, double hz, double seconds, float amp = 0.5f)
{
    std::vector<float> x (static_cast<size_t> (fs * seconds));
    for (size_t i = 0; i < x.size(); ++i) x[i] = amp * static_cast<float> (std::sin (2.0 * pi * hz * static_cast<double> (i) / fs));
    return x;
}

/** Amplitude of one frequency over [from, to), Hann windowed. */
double amplitudeAt (const std::vector<float>& x, double fs, double hz, size_t from, size_t to)
{
    double re = 0, im = 0, sum = 0;
    for (size_t i = from; i < to; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * pi * static_cast<double> (i - from) / static_cast<double> (to - from));
        const double a = 2.0 * pi * hz * static_cast<double> (i) / fs;
        re += w * x[i] * std::cos (a); im += w * x[i] * std::sin (a); sum += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / sum;
}

double db (double r) { return 20.0 * std::log10 (std::max (r, 1.0e-12)); }

/** Delay of a smooth pulse, by centroid, in milliseconds, with reported latency removed. */
double measuredDelayMs (double fs, double ms, double clock, const ClockCalibration& calibration = {})
{
    BarePath e (fs, ms, clock, calibration);
    const double centre = 0.005 * fs, width = 0.0002 * fs;
    std::vector<float> x (static_cast<size_t> (fs * (0.03 + ms * 0.0017)));
    for (size_t i = 0; i < x.size(); ++i) { const double u = (static_cast<double> (i) - centre) / width; x[i] = static_cast<float> (std::exp (-0.5 * u * u)); }
    const auto y = render (e, x);
    double num = 0, den = 0;
    for (size_t i = 0; i < y.size(); ++i) { num += static_cast<double> (i) * y[i]; den += y[i]; }
    return (num / den - centre - e.getLatencySamples()) * 1000.0 / fs;
}
}

TEST ("delay time is accurate at every host rate")
{
    double worst = 0;
    for (double fs : rates)
        for (double ms : { 0.0, 1.0, 3.0, 20.0, 333.0, 1023.0 })
        {
            const double err = std::abs (measuredDelayMs (fs, ms, nominalClockHz) - ms);
            worst = std::max (worst, err);
            CHECK (err < 0.002, "fs %.0f, set %.0f ms, error %.5f ms", fs, ms, err);
        }
    std::printf ("  worst delay error: %.3f microseconds\n", worst * 1000.0);
}

TEST ("clock limits reproduce the service-manual sweep")
{
    for (double fs : { 44100.0, 96000.0 })
        for (double clock : { ClockCalibration {}.slowestHz, ClockCalibration {}.fastestHz })
        {
            const double expected = 200.0 * nominalClockHz / clock;
            const double got = measuredDelayMs (fs, 200.0, clock);
            CHECK (std::abs (got - expected) < 0.002, "clock %.0f: %.4f ms, expected %.4f", clock, got, expected);
        }
}

TEST ("modulation depth is set by the calibration object alone")
{
    // The owner's manual's 0.5x to 1x range, swapped in without touching any other code.
    const ClockCalibration owners { 64000.0, 64000.0, 128000.0 };
    CHECK (std::abs (measuredDelayMs (48000.0, 200.0, 128000.0, owners) - 100.0) < 0.002, "0.5x range is wrong");
    DelayEngine e; e.prepare (44100.0, owners); EngineParameters p; p.balance = 1.0f; p.delayMs = 200.0;
    p.modulation = { Waveform::square, 10.0f, 0.0f }; e.setParameters (p); e.reset(); // the first half-cycle, 5 s, is the fast one
    std::vector<float> x (44100, 0.0f); x[0] = 0.5f; const auto y = render (e, x);
    const auto peak = static_cast<double> (std::max_element (y.begin(), y.end()) - y.begin()) - e.getLatencySamples();
    CHECK (std::abs (peak - 4410.0) < 12.0, "engine echo at %.0f samples", peak);
}

TEST ("the clock-domain resampler is flat to 17 kHz")
{
    double lo = 1e9, hi = -1e9;
    for (double fs : rates)
        for (double clock : { ClockCalibration {}.slowestHz, nominalClockHz, ClockCalibration {}.fastestHz })
            for (double hz : { 20.0, 100.0, 1000.0, 5000.0, 12000.0, 17000.0 })
            {
                BarePath e (fs, 5.0, clock);
                const auto y = render (e, sine (fs, hz, 0.35));
                const double g = db (amplitudeAt (y, fs, hz, static_cast<size_t> (fs * 0.05), static_cast<size_t> (fs * 0.35)) / 0.5);
                lo = std::min (lo, g); hi = std::max (hi, g);
                CHECK (std::abs (g) < 0.1, "fs %.0f clock %.0f %.0f Hz: %.3f dB", fs, clock, hz, g);
            }
    std::printf ("  response 20 Hz-17 kHz: %.3f to %+.3f dB\n", lo, hi);
}

TEST ("resampling residue stays below the original's 94 dB effect range")
{
    double worst = -200;
    for (double fs : rates)
        for (double hz : { 997.0, 5003.0, 11003.0 })
        {
            BarePath e (fs, 5.0, nominalClockHz);
            const auto y = render (e, sine (fs, hz, 0.4));
            const auto from = static_cast<size_t> (fs * 0.1), to = static_cast<size_t> (fs * 0.4);
            // Least-squares removal of the fundamental, then measure what is left.
            double ss = 0, cc = 0, sc = 0, ys = 0, yc = 0, power = 0;
            for (size_t i = from; i < to; ++i)
            {
                const double a = 2.0 * pi * hz * static_cast<double> (i) / fs, s = std::sin (a), c = std::cos (a);
                ss += s * s; cc += c * c; sc += s * c; ys += y[i] * s; yc += y[i] * c; power += static_cast<double> (y[i]) * y[i];
            }
            const double det = ss * cc - sc * sc, A = (ys * cc - yc * sc) / det, B = (yc * ss - ys * sc) / det;
            double residue = 0;
            for (size_t i = from; i < to; ++i)
            {
                const double a = 2.0 * pi * hz * static_cast<double> (i) / fs, r = y[i] - A * std::sin (a) - B * std::cos (a);
                residue += r * r;
            }
            const double level = 0.5 * db (residue / power);
            worst = std::max (worst, level);
            CHECK (level < -94.0, "fs %.0f %.0f Hz: %.1f dB", fs, hz, level);
        }
    std::printf ("  worst residue: %.1f dB\n", worst);
}

TEST ("a clock change bends audio already stored in memory")
{
    const double fs = 48000.0;
    BarePath e (fs, 400.0, ClockCalibration {}.slowestHz);
    auto first = sine (fs, 1000.0, 1.0);
    render (e, first);
    e.clock = ClockCalibration {}.fastestHz;
    const auto y = render (e, std::vector<float> (static_cast<size_t> (fs * 0.3), 0.0f));
    const double expected = 1000.0 * ClockCalibration {}.fastestHz / ClockCalibration {}.slowestHz;
    const auto from = static_cast<size_t> (fs * 0.02), to = static_cast<size_t> (fs * 0.25);
    const double at = amplitudeAt (y, fs, expected, from, to), original = amplitudeAt (y, fs, 1000.0, from, to);
    CHECK (std::abs (at - 0.5) < 0.005, "amplitude at %.0f Hz is %.4f", expected, at);
    CHECK (original < 0.001, "unshifted residue %.5f", original);
}

TEST ("changing delay time does not click")
{
    const double fs = 48000.0, hz = 220.0;
    BarePath e (fs, 100.0, nominalClockHz);
    std::vector<float> x = sine (fs, hz, 2.0), y = x;
    for (size_t i = 0; i < x.size(); i += 64)
    {
        if (i % 2048 == 0) e.memory.setDelayWords (static_cast<int> (100 + (i / 2048) * 137 % 900) * hw::wordsPerMs);
        e.process (&x[i], &y[i], 64);
    }
    double steepest = 0;
    for (size_t i = static_cast<size_t> (fs * 1.1); i + 1 < y.size(); ++i) steepest = std::max (steepest, static_cast<double> (std::abs (y[i + 1] - y[i])));
    // Sine slope plus the steepest possible slope of the crossfade itself (gain slope 1.5/fade, taps up to 1.0 apart).
    const double limit = 0.5 * 2.0 * pi * hz / fs + 1.5 * 64000.0 / DelayMemory::crossfadeTicks / fs;
    CHECK (steepest < limit * 1.02, "largest step %.5f, limit %.5f", steepest, limit);
}

TEST ("output does not depend on block size")
{
    std::mt19937 rng (1); std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    std::vector<float> x (30000); for (auto& v : x) v = d (rng);
    auto a = makeEngine (44100.0, 37.0, 0.5f); const auto ref = render (a, x, 512);
    for (int block : { 1, 7, 64, 1000, 30000 }) { auto b = makeEngine (44100.0, 37.0, 0.5f); CHECK (render (b, x, block) == ref, "block %d differs", block); }
}

TEST ("extreme parameters and bad input never produce NaN or runaway")
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    std::mt19937 rng (7); std::uniform_real_distribution<double> d (0.0, 1.0);
    for (double fs : rates)
    {
        auto e = makeEngine (fs, 1023.0); std::vector<float> b (97); bool ok = true;
        for (int i = 0; i < 3000; ++i)
        {
            EngineParameters p; p.delayMs = d (rng) * 1400.0 - 200.0; p.balance = static_cast<float> (d (rng) * 3.0 - 1.0);
            p.modulation = { static_cast<Waveform> (static_cast<int> (d (rng) * 4.0)), static_cast<float> (d (rng) * 14.0 - 2.0), static_cast<float> (d (rng) * 14.0 - 2.0) }; p.effectBypass = d (rng) > 0.9; p.hostBypass = d (rng) > 0.9;
            p.input.attenuator = static_cast<int> (d (rng) * 5.0) - 1; p.input.level = static_cast<float> (d (rng) * 30.0 - 10.0); p.input.preampOn = d (rng) > 0.2;
            p.input.mode = d (rng) > 0.5 ? PreampMode::warmDrive : PreampMode::original; p.converter = d (rng) > 0.5 ? ConverterMode::clean : ConverterMode::original;
            p.outputAttenuator = static_cast<int> (d (rng) * 5.0) - 1;
            p.feedback = static_cast<float> (d (rng) * 14.0 - 2.0); p.feedbackInvert = d (rng) > 0.5; p.outputInvert = d (rng) > 0.5; p.hold = d (rng) > 0.8; p.outputMode = static_cast<OutputMode> (static_cast<int> (d (rng) * 4.0));
            p.lowFilter = static_cast<int> (d (rng) * 6.0) - 1; p.highFilter = static_cast<int> (d (rng) * 6.0) - 1; if (i % 50 == 0) p.delayMs = nan;
            e.setParameters (p);
            for (auto& v : b) v = static_cast<float> (d (rng) * 2.0 - 1.0);
            b[3] = nan; b[4] = inf; b[5] = -inf; b[6] = 1.0e-42f; b[7] = 1.0e30f;
            auto right = b; float* pair[] { b.data(), right.data() }; const int outputs = i % 3 == 0 ? 1 : 2; // buses change too
            e.process (pair, i % 3 == 2 ? 2 : 1, outputs, static_cast<int> (b.size()));
            if (outputs == 2) for (float v : right) ok = ok && std::isfinite (v);
            for (float v : b) ok = ok && std::isfinite (v) && std::abs (v) < 1.0e31f;
        }
        CHECK (ok, "bad output at %.0f Hz", fs);
    }
}

TEST ("reset clears the memory and rate changes keep the timing")
{
    auto e = makeEngine (48000.0, 100.0); render (e, sine (48000.0, 440.0, 0.5)); e.reset();
    const auto y = render (e, std::vector<float> (24000, 0.0f));
    CHECK (std::all_of (y.begin(), y.end(), [] (float v) { return v == 0.0f; }), "audio survived reset");
    int peak[2];
    for (int k = 0; k < 2; ++k)
    {
        EngineParameters p; p.delayMs = k * 100.0; p.balance = 1.0f; e.setParameters (p);
        e.prepare (96000.0); std::vector<float> x (24000, 0.0f); x[1000] = 0.5f; const auto z = render (e, x);
        peak[k] = static_cast<int> (std::max_element (z.begin(), z.end()) - z.begin());
    }
    CHECK (peak[1] - peak[0] == 9600, "100 ms measured as %d samples", peak[1] - peak[0]);
}

TEST ("process and setParameters never allocate")
{
    auto e = makeEngine (48000.0, 250.0); std::vector<float> b (512, 0.1f); EngineParameters p; const long before = allocations.load();
    for (int i = 0; i < 200; ++i) { p.delayMs = i * 5.0; p.modulation = { static_cast<Waveform> (i % 4), 10.0f, static_cast<float> (i % 11) }; p.feedback = 8.0f; p.lowFilter = i % 4; p.highFilter = i / 4 % 4; p.hold = i % 40 > 30; e.setParameters (p); e.process (b.data(), b.data(), 512); }
    CHECK (allocations.load() == before, "%ld allocations", allocations.load() - before);
}

TEST ("ten minutes of audio keeps the delay exact")
{
    const double fs = 48000.0; int early = 0, late = 0;
    auto e = makeEngine (fs, 1023.0); std::vector<float> b (48000);
    const auto t0 = std::chrono::steady_clock::now();
    for (int s = 0; s < 600; ++s)
    {
        std::fill (b.begin(), b.end(), 0.0f); if (s == 0 || s == 598) b[0] = 0.5f;
        e.process (b.data(), b.data(), 48000);
        const auto peak = static_cast<int> (std::max_element (b.begin(), b.end()) - b.begin());
        if (s == 1) early = peak;
        if (s == 599) late = peak;
    }
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    CHECK (early == late && early > 1104, "echo moved from %d to %d", early, late);
    std::printf ("  one channel at 48 kHz uses %.2f %% of one core on this machine\n", secs / 6.0);
}


