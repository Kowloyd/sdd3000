#pragma once
#include "HardwareReference.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace rackdelay
{
/** Extension: note lengths for tempo-synchronised delay. Not part of the original unit. */
struct NoteLength { const char* name; double quarters; };

inline constexpr std::array<NoteLength, 9> noteLengths { {
    { "1/1", 4.0 }, { "1/2", 2.0 }, { "1/4", 1.0 },
    { "1/8 dotted", 0.75 }, { "1/8", 0.5 }, { "1/8 triplet", 1.0 / 3.0 },
    { "1/16 dotted", 0.375 }, { "1/16", 0.25 }, { "1/16 triplet", 1.0 / 6.0 } } };

struct SyncedDelay
{
    double milliseconds = 0.0;
    int halvings = 0;        ///< how often the note had to be halved to fit into the memory
};

/** The memory holds 1023 ms, so a longer note is halved until it fits. The echo then falls on
    a shorter note of the same kind: it stays in time instead of being cut off at 1023 ms.   */
inline SyncedDelay syncedDelay (double bpm, int noteIndex) noexcept
{
    if (! std::isfinite (bpm) || bpm <= 0.0)
        bpm = 120.0;

    const auto& note = noteLengths[static_cast<size_t> (std::clamp (noteIndex, 0, static_cast<int> (noteLengths.size()) - 1))];
    SyncedDelay d { 60000.0 / std::clamp (bpm, 10.0, 1000.0) * note.quarters, 0 };
    while (d.milliseconds > hw::maxDelayMs)
    {
        d.milliseconds *= 0.5;
        ++d.halvings;
    }
    return d;
}

/** Extension: tempo from taps, averaged over the latest beats. */
class TapTempo
{
public:
    static constexpr double slowest = 30.0, fastest = 300.0;

    /** Call on each tap, with any steadily running clock. Returns the tempo, or 0 while there is none yet. */
    double tap (double seconds) noexcept
    {
        const double interval = seconds - last;
        if (count > 0 && interval >= 0.0 && interval < 60.0 / fastest * 0.75)
            return bpm;                                         // a bounce, not a beat

        last = seconds;
        const bool pause = count == 0 || interval < 0.0 || interval > 60.0 / slowest * 1.1;
        if (pause)
        {
            count = 1;
            return bpm;
        }

        // A clearly different interval is a new tempo, not a sloppy tap.
        if (count > 1 && std::abs (interval / average() - 1.0) > 0.25)
            count = 1;

        intervals[static_cast<size_t> (count - 1) % intervals.size()] = interval;
        ++count;
        bpm = std::clamp (60.0 / average(), slowest, fastest);
        return bpm;
    }

private:
    double average() const noexcept
    {
        const int n = std::min (count - 1, static_cast<int> (intervals.size()));
        double sum = 0.0;
        for (int i = 0; i < n; ++i)
            sum += intervals[static_cast<size_t> (i)];
        return sum / n;
    }

    std::array<double, 4> intervals {};
    double last = 0.0, bpm = 0.0;
    int count = 0;                                              // taps in the current run
};
} // namespace rackdelay
