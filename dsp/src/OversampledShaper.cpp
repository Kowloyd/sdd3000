#include "rackdelay/OversampledShaper.h"
#include <cmath>

namespace rackdelay
{
namespace
{
/** Windowed sinc over +/-half host samples, cutting off at the host's Nyquist frequency. */
double kernel (double t)
{
    constexpr double pi = 3.14159265358979323846;
    const double u = std::abs (t) / OversampledShaper::half; // Blackman window
    if (u >= 1.0)
        return 0.0;
    const double sinc = t == 0.0 ? 1.0 : std::sin (pi * t) / (pi * t);
    return sinc * (0.42 + 0.5 * std::cos (pi * u) + 0.08 * std::cos (2.0 * pi * u));
}
}

OversampledShaper::OversampledShaper()
{
    // Point k lies k/4 after the sample that is `half` back.
    for (int k = 0; k < factor; ++k)
        for (int i = 0; i < 2 * half; ++i)
            up[static_cast<size_t> (k)][static_cast<size_t> (i)] = static_cast<float> (kernel (half - i - static_cast<double> (k) / factor));

    // The newest residual point is (half - 3/4) back; the output sits 2 * half back. Averaging
    // between points puts each residual another eighth of a host sample back.
    const auto pointTime = [] (int i) { return (i - (factor - 1) + 0.5) / static_cast<double> (factor) - half; };
    double sum = 0.0;
    for (int i = 0; i < taps; ++i)
        sum += kernel (pointTime (i));
    for (int i = 0; i < taps; ++i)
        down[static_cast<size_t> (i)] = static_cast<float> (kernel (pointTime (i)) / sum);
}

void OversampledShaper::reset() noexcept
{
    input.fill (0.0f);
    residual.fill (0.0f);
    position = residualPosition = 0;
    previous = 0.0;
}
} // namespace rackdelay
