#pragma once
#include <cstddef>
#include <vector>

namespace rackdelay
{
/** Kaiser-windowed sinc whose argument is TIME IN SECONDS, not samples.

    Using time as the argument keeps the cutoff at a fixed frequency on both sides
    of the clock boundary, even while the clock is being swept.                    */
class SincKernel
{
public:
    static constexpr double halfWidthSeconds = 0.0005;
    static constexpr double cutoffHz         = 20500.0;

    SincKernel();

    /** seconds must be >= 0; returns 0 outside the kernel. */
    float operator() (double seconds) const noexcept
    {
        const double x = seconds * scale;
        const auto i = static_cast<int> (x);
        if (i >= tableSize)
            return 0.0f;
        const auto f = static_cast<float> (x - i);
        const float a = table[static_cast<size_t> (i)];
        return a + f * (table[static_cast<size_t> (i) + 1] - a);
    }

private:
    static constexpr int tableSize = 8192;
    static constexpr double scale  = tableSize / halfWidthSeconds;
    std::vector<float> table;
};
} // namespace rackdelay
