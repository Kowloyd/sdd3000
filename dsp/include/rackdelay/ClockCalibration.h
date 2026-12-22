#pragma once
namespace rackdelay
{
/** The memory-clock range. This is the ONE place that sets modulation depth.

    PROVISIONAL. The defaults are the service manual's factory limits (SM p.15), which
    give 0.82x to 1.6x the displayed delay. The owner's manual (OM p.8) describes 0.5x to
    1x instead, which is { 64000, 64000, 128000 }. Replace the defaults once a real unit
    has been measured: latency, buffers and filter tables all follow from this object.   */
struct ClockCalibration
{
    double nominalHz = 64000.0;  ///< clock with modulation at zero; sets the displayed delay
    double slowestHz = 40000.0;  ///< full intensity, longest delay
    double fastestHz = 78000.0;  ///< full intensity, shortest delay

    /** Hard limits: 5 % beyond the sweep, for calibration trims. */
    constexpr double lowerLimitHz() const noexcept { return slowestHz * 0.95; }
    constexpr double upperLimitHz() const noexcept { return fastestHz * 1.05; }
};
} // namespace rackdelay
