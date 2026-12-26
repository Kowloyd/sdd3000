// Phase 6: output modes against the owner's manual, tempo sync and tap tempo.
#include "TestHarness.h"
#include "rackdelay/DelayEngine.h"
#include "rackdelay/TempoSync.h"
#include <algorithm>
#include <cmath>
#include <vector>

using namespace rackdelay;

namespace
{
constexpr double pi = 3.14159265358979323846, fs = 48000.0;
using Audio = std::vector<float>;
struct Pair { Audio left, right; };

Audio music (double seconds, double hz = 330.0, float amp = 0.1f)
{
    Audio x (static_cast<size_t> (fs * seconds));
    for (size_t i = 0; i < x.size(); ++i) { const double t = static_cast<double> (i) / fs; x[i] = amp * static_cast<float> (std::sin (2.0 * pi * hz * t) * (0.5 + 0.5 * std::sin (2.0 * pi * 3.0 * t))); }
    return x;
}
void run (DelayEngine& e, const EngineParameters& p, Pair& s, int inputs, int outputs)
{
    e.setParameters (p); float* pair[] { s.left.data(), s.right.data() }; e.process (pair, inputs, outputs, static_cast<int> (s.left.size()));
}
/** Mono track in, both outputs back. */
Pair render (const EngineParameters& p, const Audio& x) { DelayEngine e; e.setParameters (p); e.prepare (fs); Pair s { x, Audio (x.size(), 0.0f) }; run (e, p, s, 1, 2); return s; }
Pair renderStereo (const EngineParameters& p, Pair s) { DelayEngine e; e.setParameters (p); e.prepare (fs); run (e, p, s, 2, 2); return s; }

double worst (const Audio& a, const Audio& b, float sign = 1.0f) { double w = 0; for (size_t i = 0; i < a.size(); ++i) w = std::max (w, static_cast<double> (std::abs (a[i] - sign * b[i]))); return w; }
double peak (const Audio& a) { double w = 0; for (float v : a) w = std::max (w, static_cast<double> (std::abs (v))); return w; }
Audio monoSum (const Pair& s) { Audio m (s.left.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (s.left[i] + s.right[i]); return m; }

EngineParameters chorus (OutputMode mode, float balance = 0.4f)
{
    EngineParameters p; p.outputMode = mode; p.balance = balance; p.delayMs = 23.0; p.feedback = 3.0f; p.modulation = { Waveform::triangle, 4.0f, 5.0f }; p.converter = ConverterMode::clean; return p;
}
const OutputMode everyMode[] { OutputMode::stereo, OutputMode::mono, OutputMode::directAndMix, OutputMode::plusAndMinus };
}

TEST ("outputs carry what the owner's manual says")
{
    const auto x = music (0.6); const auto directOnly = render (chorus (OutputMode::mono, 0.0f), x).left, effectOnly = render (chorus (OutputMode::mono, 1.0f), x).left;
    Audio plus (x.size()), minus (x.size()); for (size_t i = 0; i < x.size(); ++i) { plus[i] = 0.6f * directOnly[i] + 0.4f * effectOnly[i]; minus[i] = 0.6f * directOnly[i] - 0.4f * effectOnly[i]; }

    const auto a = render (chorus (OutputMode::directAndMix), x), b = render (chorus (OutputMode::plusAndMinus), x), m = render (chorus (OutputMode::mono), x);
    CHECK (worst (a.left, directOnly) < 1e-6 && worst (a.right, plus) < 1e-6, "Stereo A: DIRECT off by %.7f, +MIX by %.7f", worst (a.left, directOnly), worst (a.right, plus));
    CHECK (worst (b.left, plus) < 1e-6 && worst (b.right, minus) < 1e-6, "Stereo B: +MIX off by %.7f, -MIX by %.7f", worst (b.left, plus), worst (b.right, minus));
    CHECK (m.left == m.right && worst (m.left, plus) < 1e-6, "mono is wrong");

    auto p = chorus (OutputMode::plusAndMinus); p.outputInvert = true; const auto inverted = render (p, x);
    CHECK (worst (inverted.left, minus) < 1e-6 && inverted.right == b.right, "INV must flip +MIX and leave -MIX alone");
    p = chorus (OutputMode::directAndMix, 1.0f); const auto split = render (p, x); CHECK (worst (split.left, directOnly) < 1e-6 && worst (split.right, effectOnly) < 1e-6, "BALANCE 10 must give direct left, effect right");
}

TEST ("mono compatibility: only +MIX / -MIX loses its effect in mono, as the manual warns")
{
    const auto x = music (0.6); const auto direct = render (chorus (OutputMode::mono, 0.0f), x).left;
    for (auto mode : everyMode)
    {
        const auto sum = monoSum (render (chorus (mode), x)); Audio effect (sum.size()); const float directGain = mode == OutputMode::directAndMix ? 0.8f : 0.6f; for (size_t i = 0; i < sum.size(); ++i) effect[i] = sum[i] - directGain * direct[i];
        const double left = peak (effect); CHECK (mode == OutputMode::plusAndMinus ? left < 1e-6 : left > 0.015, "mode %d leaves %.5f of effect", static_cast<int> (mode), left);
    }
}

TEST ("stereo mode keeps a stereo track stereo, and adds no width of its own")
{
    const auto l = music (0.6, 330.0), r = music (0.6, 470.0, 0.07f); auto p = chorus (OutputMode::stereo); const auto s = renderStereo (p, { l, r });
    CHECK (worst (s.left, render (p, l).left) < 1e-6 && worst (s.right, render (p, r).left) < 1e-6, "channels leak into each other");
    const auto same = renderStereo (p, { l, l }); CHECK (same.left == same.right, "identical input became stereo"); const auto fromMono = render (p, l); CHECK (fromMono.left == fromMono.right, "mono track became stereo");
}

TEST ("the hardware modes hear a stereo track as its mono sum")
{
    const auto l = music (0.6, 330.0), r = music (0.6, 470.0, 0.07f); const auto sum = monoSum ({ l, r });
    for (auto mode : { OutputMode::mono, OutputMode::directAndMix, OutputMode::plusAndMinus })
    {
        const auto a = renderStereo (chorus (mode), { l, r }), b = render (chorus (mode), sum); CHECK (worst (a.left, b.left) < 1e-6 && worst (a.right, b.right) < 1e-6, "mode %d: %.7f %.7f", static_cast<int> (mode), worst (a.left, b.left), worst (a.right, b.right));
    }
}

TEST ("a mono track always gets +MIX")
{
    const auto x = music (0.6); const auto expected = render (chorus (OutputMode::mono), x).left;
    for (auto mode : everyMode)
    {
        const auto p = chorus (mode); DelayEngine e; e.setParameters (p); e.prepare (fs); Pair warm { Audio (4800, 0.0f), {} }; warm.right.resize (4800); run (e, p, warm, 1, 1); e.reset();
        Pair s { x, {} }; s.right.resize (x.size()); run (e, p, s, 1, 1); CHECK (worst (s.left, expected) < 1e-6, "mode %d differs by %.6f", static_cast<int> (mode), worst (s.left, expected));
    }
}

TEST ("both bypasses work in every mode")
{
    const auto l = music (0.4, 330.0), r = music (0.4, 470.0, 0.07f);
    for (auto mode : everyMode)
    {
        auto p = chorus (mode); p.effectBypass = true; const auto direct = render (p, l), reference = render (chorus (OutputMode::mono, 0.0f), l); CHECK (worst (direct.left, reference.left) < 1e-6 && worst (direct.right, reference.left) < 1e-6, "front-panel BYPASS, mode %d", static_cast<int> (mode));
        p.effectBypass = false; p.hostBypass = true; DelayEngine e; e.setParameters (p); e.prepare (fs); Pair s { l, r }; run (e, p, s, 2, 2); const auto lat = static_cast<size_t> (e.getLatencySamples()); bool same = true;
        for (size_t i = lat; i < l.size(); ++i) same = same && s.left[i] == l[i - lat] && s.right[i] == r[i - lat];
        CHECK (same, "host bypass is not the untouched stereo input, mode %d", static_cast<int> (mode));
    }
}

TEST ("changing the output mode never clicks and never finds an old memory")
{
    auto p = chorus (OutputMode::stereo, 0.5f); p.delayMs = 200.0; DelayEngine e; e.setParameters (p); e.prepare (fs); const double hz = 150.0; double steepest = 0; float last[2] {}; size_t n = 0;
    for (int k = 0; k < 24; ++k)
    {
        p.outputMode = everyMode[(k * 3 + k / 4) % 4]; Pair s { Audio (6000), Audio (6000) }; for (size_t i = 0; i < 6000; ++i, ++n) { const double a = 2.0 * pi * hz * static_cast<double> (n) / fs; s.left[i] = 0.1f * static_cast<float> (std::sin (a)); s.right[i] = 0.1f * static_cast<float> (std::cos (a)); }
        run (e, p, s, 2, 2); for (size_t i = 0; i < 6000; ++i) { const float now[] { s.left[i], s.right[i] }; for (int c = 0; c < 2; ++c) { if (n > 20000) steepest = std::max (steepest, static_cast<double> (std::abs (now[c] - last[c]))); last[c] = now[c]; } }
    }
    CHECK (steepest < 0.0035, "largest step %.5f; the tone itself moves by up to 0.0020", steepest);
}

TEST ("notes give the right time, and long ones are halved until they fit")
{
    const struct { double bpm; int note; double ms; int halvings; } table[] {
        { 120, 2, 500, 0 }, { 120, 1, 1000, 0 }, { 120, 0, 1000, 1 }, { 120, 3, 375, 0 }, { 120, 4, 250, 0 }, { 120, 5, 500.0 / 3, 0 }, { 120, 6, 187.5, 0 }, { 120, 7, 125, 0 }, { 120, 8, 250.0 / 3, 0 },
        { 60, 2, 1000, 0 }, { 58, 2, 60000.0 / 58 / 2, 1 }, { 40, 0, 750, 3 }, { 112, 3, 60000.0 / 112 * 0.75, 0 } };
    for (auto& t : table) { const auto d = syncedDelay (t.bpm, t.note); CHECK (std::abs (d.milliseconds - t.ms) < 1e-9 && d.halvings == t.halvings, "%s at %.0f BPM: %.3f ms after %d halvings", noteLengths[static_cast<size_t> (t.note)].name, t.bpm, d.milliseconds, d.halvings); }
    for (double bpm : { -5.0, 0.0, 1.0e-9, 1.0e9, std::nan ("") }) for (int note : { -3, 0, 8, 99 }) { const auto d = syncedDelay (bpm, note); CHECK (d.milliseconds > 0.0 && d.milliseconds <= 1023.0, "%.3g BPM gives %.3f ms", bpm, d.milliseconds); }
}

TEST ("synced echoes stay on the beat to within a hundredth of a millisecond")
{
    // Ten repeats of a dotted eighth at 112 BPM: an error in the setting would add up.
    EngineParameters p; p.balance = 1.0f; p.converter = ConverterMode::clean; p.delayMs = syncedDelay (112.0, 3).milliseconds; Audio x (static_cast<size_t> (fs * 1.0), 0.0f); x[100] = 0.5f;
    const auto y = render (p, x).left; double num = 0, den = 0; const auto at = static_cast<size_t> (std::max_element (y.begin(), y.end()) - y.begin()); for (size_t i = at - 3; i <= at + 3; ++i) { num += static_cast<double> (i) * y[i] * y[i]; den += static_cast<double> (y[i]) * y[i]; }
    p.delayMs = 400.0; const auto z = render (p, x).left; double num0 = 0, den0 = 0; const auto at0 = static_cast<size_t> (std::max_element (z.begin(), z.end()) - z.begin()); for (size_t i = at0 - 3; i <= at0 + 3; ++i) { num0 += static_cast<double> (i) * z[i] * z[i]; den0 += static_cast<double> (z[i]) * z[i]; }
    const double measured = (num / den - num0 / den0) * 1000.0 / fs, wanted = 60000.0 / 112.0 * 0.75 - 400.0; CHECK (std::abs (measured - wanted) < 0.01, "%.4f ms, wanted %.4f", measured, wanted);
}

TEST ("tap tempo averages, forgives, restarts and ignores bounces")
{
    TapTempo t; CHECK (t.tap (10.0) == 0.0, "one tap is not a tempo"); CHECK (std::abs (t.tap (10.5) - 120.0) < 1e-9, "two taps");
    const double sloppy[] { 11.02, 11.49, 12.01, 12.5 }; double bpm = 0; for (double s : sloppy) bpm = t.tap (s); CHECK (std::abs (bpm - 120.0) < 1.5, "sloppy taps give %.2f", bpm);
    CHECK (t.tap (12.53) == bpm, "a bounce changed the tempo"); CHECK (t.tap (20.0) == bpm, "a pause must keep the tempo"); CHECK (std::abs (t.tap (20.75) - 80.0) < 1e-9, "new tempo after a pause");
    t.tap (21.5); CHECK (std::abs (t.tap (21.9) - 150.0) < 1e-9, "a clear change must take over at once"); CHECK (std::abs (t.tap (22.3) - 150.0) < 1e-9, "and hold");
    CHECK (t.tap (5.0) > 0.0, "a clock that jumps back must not break it");
}
