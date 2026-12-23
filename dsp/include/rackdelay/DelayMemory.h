#pragma once
#include "HardwareReference.h"
#include <cstdint>
#include <vector>

namespace rackdelay
{
/** The unit's 64K-word memory, addressed in clock ticks.

    Delay is always a whole number of words, as in the hardware; sub-word timing
    comes from the clock. The hardware jumps when the time is changed. Here two
    read taps are crossfaded instead, so the change does not click.             */
class DelayMemory
{
public:
    static constexpr int crossfadeTicks = 512; // 8 ms at the nominal clock

    DelayMemory() : words (static_cast<size_t> (hw::memoryWords), 0.0f) {}

    void reset() noexcept;

    /** Request a delay in words (clamped to the memory). Takes effect by crossfade. */
    void setDelayWords (int newDelay) noexcept;

    /** Jump without a crossfade, for use before audio starts. */
    void setDelayWordsImmediately (int newDelay) noexcept;

    /** HOLD: loop the last 1.023 s without re-converting it, so it never degrades. New input is
        ignored. The hardware switches at once; here the 8 ms after the press are blended from
        live input into the start of the loop, so that the seam is silent.                     */
    void setHold (bool shouldHold) noexcept { holding = shouldHold; }

    /** One clock is begin(), then read() and write(). read() may come first only when every
        active tap is at least one word long, which lets feedback close without extra delay.   */
    void begin() noexcept;
    bool canReadBeforeWrite() const noexcept { return current > 0 && next > 0; }
    float read() noexcept;
    void write (float input) noexcept;

    /** The simple case: write one word and read the delayed one. Zero delay returns the input. */
    float tick (float input) noexcept
    {
        begin();
        write (input);
        return read();
    }

private:
    static int clampDelay (int d) noexcept;
    float at (int delay) const noexcept
    {
        return words[(writeIndex - static_cast<uint32_t> (delay)) & (hw::memoryWords - 1)];
    }

    std::vector<float> words;
    uint32_t writeIndex = 0;
    int requested = 0, current = 0, next = 0, fadePosition = 0;
    int holdPosition = 0;
    bool fading = false, holding = false;
};
} // namespace rackdelay
