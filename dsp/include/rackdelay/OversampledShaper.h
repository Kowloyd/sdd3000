#pragma once
#include <array>
#include <cmath>
#include <cstddef>

namespace rackdelay
{
/** Applies a memoryless curve at four times the host rate, without touching clean audio.

    The curve supplies removed(v) = v - curve(v) and its integral. Using the mean value of
    removed() between points (first-order antiderivative anti-aliasing) suppresses the
    harmonics that would still fold at four times oversampling.

    Only the DIFFERENCE between input and shaped signal is oversampled and filtered; it is
    subtracted from a plain delayed copy. Below clipping the difference is exactly zero, so
    the stage is then a pure delay, as transparent as the op-amp it stands for.            */
class OversampledShaper
{
public:
    static constexpr int factor = 4;
    static constexpr int half = 8;                 ///< kernel half-width in host samples
    static constexpr int latency = 2 * half;

    OversampledShaper();
    void reset() noexcept;

    template <typename Curve>
    float process (float x, const Curve& curve) noexcept
    {
        position = (position + 1) & (size - 1);
        input[position] = input[position + size] = x;

        // Newest usable point is `half` samples back; build the four points from there.
        const float* newest = &input[position + size];
        for (int k = 0; k < factor; ++k)
        {
            float v = 0.0f;
            for (int i = 0; i < 2 * half; ++i)
                v += up[static_cast<size_t> (k)][static_cast<size_t> (i)] * newest[-i];

            const double now = v, step = now - previous;
            const double mean = std::abs (step) > 1.0e-3 ? (curve.integral (now) - curve.integral (previous)) / step
                                                         : curve.removed (0.5 * (now + previous));
            previous = now;
            const size_t slot = residualPosition + static_cast<size_t> (k);
            residual[slot] = residual[slot + residualSize] = static_cast<float> (mean);
        }

        const float* r = &residual[residualPosition + residualSize + factor - 1];
        float removed = 0.0f;
        for (int i = 0; i < taps; ++i)
            removed += down[static_cast<size_t> (i)] * r[-i];
        residualPosition = (residualPosition + factor) & (residualSize - 1);

        return newest[-latency] - removed;
    }

private:
    static constexpr size_t size = 32, residualSize = 128;
    static constexpr int taps = 2 * half * factor + factor;

    std::array<std::array<float, 2 * half>, factor> up {};
    std::array<float, taps> down {};
    std::array<float, 2 * size> input {};
    std::array<float, 2 * residualSize> residual {};
    size_t position = 0, residualPosition = 0;
    double previous = 0.0;
};

/** An ideal amplifier up to its supply limit: hard clipping at +/-limit volts. */
struct SupplyLimit
{
    double limit;
    double removed (double v) const noexcept { return std::abs (v) <= limit ? 0.0 : v - std::copysign (limit, v); }
    double integral (double v) const noexcept
    {
        const double over = std::abs (v) - limit;
        return over <= 0.0 ? 0.0 : 0.5 * over * over;
    }
};
} // namespace rackdelay
