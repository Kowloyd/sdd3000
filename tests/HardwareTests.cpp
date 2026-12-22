// Phase 3: does the model behave like the documented hardware?
// "spec" in a message means a figure printed by KORG; "circuit" means computed from the schematic.
#include "TestHarness.h"
#include "rackdelay/DelayEngine.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>

using namespace rackdelay;

namespace
{
constexpr double pi = 3.14159265358979323846;
double db (double r) { return 20.0 * std::log10 (std::max (r, 1.0e-12)); }

/** A sine at a hardware level in dBm, as the host would deliver it. */
std::vector<float> toneDbm (double fs, double hz, double dBm, double seconds)
{
    const double amp = hw::dBm0PeakVolts * std::pow (10.0, dBm / 20.0) / hw::voltsAtFullScale;
    std::vector<float> x (static_cast<size_t> (fs * seconds));
    for (size_t i = 0; i < x.size(); ++i) x[i] = static_cast<float> (amp * std::sin (2.0 * pi * hz * static_cast<double> (i) / fs));
    return x;
}

std::vector<float> render (const EngineParameters& p, const std::vector<float>& x, double fs)
{
    DelayEngine e; e.setParameters (p); e.prepare (fs); auto y = x; e.process (y.data(), y.data(), static_cast<int> (y.size())); return y;
}

EngineParameters direct() { EngineParameters p; p.balance = 0.0f; return p; }
EngineParameters effect() { EngineParameters p; p.balance = 1.0f; p.delayMs = 10.0; return p; }

std::complex<double> bin (const std::vector<float>& y, double fs, double hz)
{
    // Blackman-Harris, over the settled part.
    const size_t from = y.size() / 4, n = y.size() - from; std::complex<double> sum = 0; double weight = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double u = 2.0 * pi * static_cast<double> (i) / static_cast<double> (n);
        const double w = 0.35875 - 0.48829 * std::cos (u) + 0.14128 * std::cos (2 * u) - 0.01168 * std::cos (3 * u);
        sum += w * y[from + i] * std::polar (1.0, -2.0 * pi * hz * static_cast<double> (i) / fs); weight += w;
    }
    return 2.0 * sum / weight;
}

/** Harmonics 2-9 relative to the fundamental, as a ratio. */
double thd (const std::vector<float>& y, double fs, double hz)
{
    double h = 0; for (int k = 2; k < 10; ++k) if (k * hz < fs / 2) h += std::norm (bin (y, fs, k * hz));
    return std::sqrt (h) / std::abs (bin (y, fs, hz));
}
double gainDb (const std::vector<float>& x, const std::vector<float>& y, double fs, double hz) { return db (std::abs (bin (y, fs, hz)) / std::abs (bin (x, fs, hz))); }

double circuitEffectGain (double hz, double clock)
{
    const double u = pi * hz / clock;
    return std::abs (circuit::preEmphasis (hz) * circuit::antiAlias (hz) * circuit::reconstruction (hz) * circuit::deEmphasis (hz))
           * hw::converterDriveGain * hw::adcBufferGain / hw::rangeDivider * std::sin (u) / u;
}

double aWeight (double f)
{
    const double f2 = f * f;
    return 1.2589 * 12194.0 * 12194.0 * f2 * f2 / ((f2 + 20.6 * 20.6) * std::sqrt ((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
}
}

TEST ("ORIGINAL preamp is the default, and the spec's input ranges are level-matched")
{
    CHECK (EngineParameters {}.input.mode == PreampMode::original && EngineParameters {}.converter == ConverterMode::original, "defaults changed");
    const double fs = 48000.0, nominal[] { 4.0, -10.0, -30.0 };
    for (int range = 0; range < 3; ++range)
    {
        auto p = direct(); p.input.attenuator = range;
        const auto y = render (p, toneDbm (fs, 1000.0, nominal[range], 0.5), fs);
        const double out = db (std::abs (bin (y, fs, 1000.0)) * hw::voltsAtFullScale / hw::dBm0PeakVolts);
        CHECK (std::abs (out - 4.0) < 0.3, "range %d gives %.2f dBm out, spec nominal is +4", range, out);
    }
}

TEST ("ORIGINAL preamp is clean up to the spec's maximum input, then clips hard")
{
    const double fs = 48000.0, spec[] { 21.0, 7.0, -13.0 };
    for (int range = 0; range < 3; ++range)
    {
        auto p = direct(); p.input.attenuator = range;
        const double below = thd (render (p, toneDbm (fs, 1000.0, spec[range] - 0.4, 0.5), fs), fs, 1000.0);
        const double above = thd (render (p, toneDbm (fs, 1000.0, spec[range] + 1.0, 0.5), fs), fs, 1000.0);
        CHECK (below < 5.0e-5, "range %d: %.5f %% THD 0.4 dB under maximum, spec 0.005 %%", range, below * 100);
        CHECK (above > 0.01, "range %d: only %.3f %% THD 1 dB over maximum", range, above * 100);
        std::printf ("  range %d: THD %.5f %% just under max input, %.2f %% at +1 dB\n", range, below * 100, above * 100);
    }
}

TEST ("direct response meets the spec, 20 Hz to 20 kHz within 0.5 dB")
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (double hz : { 20.0, 100.0, 1000.0, 10000.0, 20000.0 })
        {
            const auto x = toneDbm (fs, hz, 0.0, 0.8); const double g = gainDb (x, render (direct(), x, fs), fs, hz);
            CHECK (std::abs (g) < 0.5, "%.0f Hz at %.0f: %.2f dB", hz, fs, g);
        }
}

TEST ("the -30 range keeps its coupling-capacitor bass rolloff")
{
    const double fs = 48000.0; auto p = direct(); p.input.attenuator = 2;
    const auto lo = toneDbm (fs, 10.0, -40.0, 3.0), mid = toneDbm (fs, 1000.0, -40.0, 0.5);
    const double drop = gainDb (lo, render (p, lo, fs), fs, 10.0) - gainDb (mid, render (p, mid, fs), fs, 1000.0);
    CHECK (std::abs (drop + 3.1) < 0.4, "10 Hz is %.2f dB, circuit about -3.1", drop);
}

TEST ("WARM DRIVE is progressive and matches ORIGINAL at low level")
{
    const double fs = 96000.0; auto w = direct(), o = direct(); w.input.mode = PreampMode::warmDrive; double last = 0;
    const auto quiet = toneDbm (fs, 1000.0, -30.0, 0.3);
    const double difference = gainDb (quiet, render (w, quiet, fs), fs, 1000.0) - gainDb (quiet, render (o, quiet, fs), fs, 1000.0);
    CHECK (std::abs (difference) < 0.05, "small-signal gain differs by %.3f dB", difference);
    for (double level : { -10.0, 0.0, 6.0, 12.0, 18.0, 24.0 })
    {
        const auto y = render (w, toneDbm (fs, 1000.0, level, 0.3), fs); const double d = thd (y, fs, 1000.0);
        CHECK (d > last, "THD fell to %.4f %% at %+.0f dBm", d * 100, level); last = d;
        std::printf ("  %+3.0f dBm: %.3f %%\n", level, d * 100);
    }
    CHECK (last > 0.1, "too little drive");
}

TEST ("digital filters follow the schematic's analogue responses at every clock speed")
{
    double worst = 0;
    for (double clock : { 40000.0, 52000.0, 64000.0, 78000.0 })
        for (double hz : { 30.0, 300.0, 1000.0, 3000.0, 6000.0, 9000.0, 12000.0, 15000.0, 17000.0 })
        {
            AnalogFilterBank f; f.prepare ({}); f.setClock (clock);
            std::complex<double> a = 0, b = 0; const int n = 40000;
            for (int i = 0; i < n; ++i)
            {
                const double t = 2.0 * pi * hz * i / clock; const auto x = static_cast<float> (std::cos (t));
                const float y = f.reconstructAndDeEmphasise (f.antiAlias (f.preEmphasis (x)));
                const double w = 0.5 - 0.5 * std::cos (2.0 * pi * i / n); a += w * y * std::polar (1.0, -t); b += w * x * std::polar (1.0, -t);
            }
            const double expected = db (circuitEffectGain (hz, clock) / (hw::converterDriveGain * hw::adcBufferGain / hw::rangeDivider));
            const double error = db (std::abs (a / b)) - expected; worst = std::max (worst, std::abs (error));
            CHECK (std::abs (error) < (clock < 50000.0 ? 1.75 : 0.5), "clock %.0f, %.0f Hz: %.2f dB off", clock, hz, error);
        }
    // Only the last kilohertz at the slowest clock, close to its 20 kHz Nyquist limit, needs the wider limit.
    std::printf ("  worst deviation from the circuit: %.2f dB\n", worst);
}

TEST ("effect path: overall response")
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        double reference = 0;
        for (double hz : { 1000.0, 20.0, 100.0, 5000.0, 10000.0, 15000.0, 16000.0, 17000.0 })
        {
            const auto x = toneDbm (fs, hz, 0.0, 0.8); const double g = gainDb (x, render (effect(), x, fs), fs, hz); if (hz == 1000.0) reference = g;
            const double expected = db (circuitEffectGain (hz, 64000.0) / 0.99996);
            CHECK (std::abs (g - expected) < 0.6, "%.0f Hz at %.0f: %.2f dB, circuit %.2f", hz, fs, g, expected);
            if (fs == 48000.0) std::printf ("  %5.0f Hz %+.2f dB re 1 kHz\n", hz, g - reference);
        }
    }
}

TEST ("converter: two ranges, 12 bits in each, no error beyond half a step")
{
    double fine = 0, coarse = 0;
    for (double v = -12.29; v < 12.29; v += 0.00037)
    {
        const auto w = VintageConverter::encode (static_cast<float> (v)); const double e = std::abs (VintageConverter::decode (w) - v);
        CHECK (w.attenuated == (std::abs (static_cast<float> (v)) > static_cast<float> (hw::rangeThreshold)), "wrong range at %.4f", v);
        CHECK (w.code >= -2048 && w.code <= 2047, "code %d", w.code); (w.attenuated ? coarse : fine) = std::max (w.attenuated ? coarse : fine, e);
    }
    CHECK (fine <= VintageConverter::fineStep * 0.501 && coarse <= VintageConverter::coarseStep * 0.501, "errors %.5f, %.5f V", fine, coarse);
    CHECK (VintageConverter::decode (VintageConverter::encode (0.0f)) == 0.0f, "silence is not silent");
    std::printf ("  steps: %.2f mV below %.2f V, %.2f mV above\n", VintageConverter::fineStep * 1e3, hw::rangeThreshold, VintageConverter::coarseStep * 1e3);
}

TEST ("effect distortion is within the spec's 0.03 % at 1 kHz")
{
    const double fs = 48000.0;
    for (double level : { 4.0, 14.0, 20.0 })
    {
        const double d = thd (render (effect(), toneDbm (fs, 997.0, level, 1.0), fs), fs, 997.0);
        CHECK (d < 3.0e-4, "%.4f %% at %+.0f dBm", d * 100, level); std::printf ("  %+3.0f dBm: %.4f %%\n", level, d * 100);
    }
}

TEST ("effect dynamic range comes out near the spec's 94 dB A-weighted")
{
    // Low-level tone, tone removed, remaining noise A-weighted and compared with the maximum output.
    const double fs = 48000.0, hz = 997.0; auto range = [&] (ConverterMode mode)
    {
        auto p = effect(); p.converter = mode; const auto y = render (p, toneDbm (fs, hz, -36.0, 1.5), fs);
        const size_t n = 1 << 13, from = y.size() - 4 * n; double noise = 0;
        for (size_t seg = 0; seg < 4; ++seg)
            for (size_t k = 4; k < n / 2; ++k)
            {
                const double f = static_cast<double> (k) * fs / static_cast<double> (n); if (std::abs (f - hz) < 30.0) continue;
                std::complex<double> sum = 0; const std::complex<double> step = std::polar (1.0, -2.0 * pi * static_cast<double> (k) / static_cast<double> (n)); std::complex<double> r = 1.0;
                for (size_t i = 0; i < n; ++i) { sum += r * (static_cast<double> (y[from + seg * n + i]) * (0.5 - 0.5 * std::cos (2.0 * pi * static_cast<double> (i) / static_cast<double> (n)))); r *= step; }
                const double a = aWeight (f); noise += std::norm (sum) * a * a;
            }
        const double rms = std::sqrt (2.0 * noise / 4.0 / (0.375 * static_cast<double> (n) * static_cast<double> (n)));
        return db (hw::opAmpSwing / hw::voltsAtFullScale / std::sqrt (2.0) / rms);
    };
    const double original = range (ConverterMode::original), clean = range (ConverterMode::clean);
    CHECK (std::abs (original - 94.0) < 4.0, "%.1f dB", original); CHECK (clean > original + 6.0, "clean mode only %.1f dB", clean);
    std::printf ("  ORIGINAL %.1f dB, CLEAN %.1f dB\n", original, clean);
}

TEST ("effect path overloads earlier in the treble, as emphasis implies")
{
    const double fs = 96000.0; auto p = effect(); p.converter = ConverterMode::clean; double onset[2] {};
    for (int k = 0; k < 2; ++k)
        for (double level = 0.0; level < 30.0; level += 0.25)
        {
            DelayEngine e; e.setParameters (p); e.prepare (fs); auto x = toneDbm (fs, k == 0 ? 200.0 : 8000.0, level, 0.05); e.process (x.data(), x.data(), static_cast<int> (x.size()));
            if (e.takeHeadroomDb() > 3.0f) { onset[k] = level; break; }
        }
    CHECK (std::abs ((onset[0] - onset[1]) - 7.0) < 1.0, "8 kHz overloads %.1f dB earlier than 200 Hz", onset[0] - onset[1]);
    std::printf ("  red LED at %+.1f dBm (200 Hz) and %+.1f dBm (8 kHz)\n", onset[0], onset[1]);
}

TEST ("bypass, preamp-off and output attenuator")
{
    const double fs = 48000.0; const auto x = toneDbm (fs, 440.0, 4.0, 0.5);
    EngineParameters p; p.hostBypass = true; p.input.level = 9.0f; DelayEngine e; e.setParameters (p); e.prepare (fs); const auto lat = static_cast<size_t> (e.getLatencySamples());
    auto y = render (p, x, fs); bool same = true; for (size_t i = lat; i < y.size(); ++i) same = same && y[i] == x[i - lat]; CHECK (same, "host bypass is not bit-identical");
    p = {}; p.effectBypass = true; p.input.level = 10.0f; y = render (p, x, fs);
    CHECK (std::abs (gainDb (x, y, fs, 440.0) - 6.04) < 0.1, "front-panel bypass must keep the preamp: %.2f dB", gainDb (x, y, fs, 440.0));
    p.input.preampOn = false; y = render (p, x, fs); CHECK (std::abs (gainDb (x, y, fs, 440.0)) < 0.05, "preamp off is not unity: %.3f dB", gainDb (x, y, fs, 440.0));
    p.outputAttenuator = 2; y = render (p, x, fs); CHECK (std::abs (gainDb (x, y, fs, 440.0) + 24.0) < 0.05, "-20 dBm output range is wrong");
}

TEST ("clipping: everything that is not a harmonic stays low")
{
    // 15 dB into hard clipping. Power below 20 kHz, away from every harmonic, against the total.
    for (double hz : { 1249.0, 4999.0 })
    {
        const double fs = 48000.0; auto p = direct(); p.input.level = 10.0f; const auto y = render (p, toneDbm (fs, hz, 24.0, 0.5), fs);
        const size_t n = 8192, from = y.size() - n; double harmonic = 0, other = 0;
        for (size_t k = 8; k < n / 2; ++k)
        {
            const double f = static_cast<double> (k) * fs / static_cast<double> (n); if (f > 20000.0) break;
            std::complex<double> sum = 0, r = 1.0; const auto step = std::polar (1.0, -2.0 * pi * static_cast<double> (k) / static_cast<double> (n));
            for (size_t i = 0; i < n; ++i)
            {
                const double u = 2.0 * pi * static_cast<double> (i) / static_cast<double> (n);
                sum += r * (y[from + i] * (0.35875 - 0.48829 * std::cos (u) + 0.14128 * std::cos (2 * u) - 0.01168 * std::cos (3 * u))); r *= step;
            }
            const double distance = std::abs (f - hz * std::round (f / hz)); (distance < 5.0 * fs / static_cast<double> (n) ? harmonic : other) += std::norm (sum);
        }
        const double level = 0.5 * db (other / harmonic); std::printf ("  %.0f Hz: %.1f dB\n", hz, level); CHECK (level < -60.0, "%.0f Hz: %.1f dB", hz, level);
    }
}

TEST ("silence costs no more CPU than music")
{
    const double fs = 48000.0; auto p = effect(); DelayEngine e; e.setParameters (p); e.prepare (fs); double seconds[2] {};
    auto music = toneDbm (fs, 700.0, 4.0, 1.0);
    for (int pass = 0; pass < 2; ++pass)
        for (int s = 0; s < 12; ++s)
        {
            auto b = pass == 0 ? music : std::vector<float> (music.size(), 0.0f); const auto t = std::chrono::steady_clock::now();
            e.process (b.data(), b.data(), static_cast<int> (b.size())); if (s > 1) seconds[pass] += std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count();
        }
    CHECK (seconds[1] < seconds[0] * 1.5, "music %.3f s, silence %.3f s", seconds[0], seconds[1]);
    std::printf ("  one channel: %.2f %% of a core\n", seconds[0] * 10.0);
}

int main() { return test::runAll(); }
