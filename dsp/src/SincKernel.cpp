#include "rackdelay/SincKernel.h"
#include <cmath>

namespace rackdelay
{
namespace
{
double besselI0 (double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 60; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
    }
    return sum;
}
}

SincKernel::SincKernel() : table (static_cast<size_t> (tableSize) + 1)
{
    constexpr double pi = 3.14159265358979323846;
    constexpr double beta = 10.06; // about 100 dB stopband
    const double norm = besselI0 (beta);

    for (int i = 0; i <= tableSize; ++i)
    {
        const double u = static_cast<double> (i) / tableSize;
        const double a = 2.0 * pi * cutoffHz * u * halfWidthSeconds;
        const double sinc = i == 0 ? 1.0 : std::sin (a) / a;
        table[static_cast<size_t> (i)] = static_cast<float> (sinc * besselI0 (beta * std::sqrt (1.0 - u * u)) / norm);
    }
}
} // namespace rackdelay
