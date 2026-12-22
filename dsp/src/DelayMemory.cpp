#include "rackdelay/DelayMemory.h"
#include <algorithm>

namespace rackdelay
{
int DelayMemory::clampDelay (int d) noexcept { return std::clamp (d, 0, hw::memoryWords - 1); }

void DelayMemory::reset() noexcept
{
    std::fill (words.begin(), words.end(), 0.0f);
    writeIndex = 0;
    setDelayWordsImmediately (requested);
}

void DelayMemory::setDelayWords (int newDelay) noexcept { requested = clampDelay (newDelay); }

void DelayMemory::setDelayWordsImmediately (int newDelay) noexcept
{
    requested = current = next = clampDelay (newDelay);
    fading = false;
    fadePosition = 0;
}

float DelayMemory::tick (float input) noexcept
{
    ++writeIndex;
    words[writeIndex & (hw::memoryWords - 1)] = input;

    // A change during a fade waits for that fade to finish; the latest request wins.
    if (! fading && requested != current)
    {
        next = requested;
        fading = true;
        fadePosition = 0;
    }

    if (! fading)
        return read (current);

    ++fadePosition;
    const float x = static_cast<float> (fadePosition) / static_cast<float> (crossfadeTicks);
    const float g = x * x * (3.0f - 2.0f * x);
    const float a = read (current), b = read (next);

    if (fadePosition == crossfadeTicks)
    {
        current = next;
        fading = false;
    }
    return a + g * (b - a);
}
} // namespace rackdelay
