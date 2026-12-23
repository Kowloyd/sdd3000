#include "rackdelay/DelayMemory.h"
#include <algorithm>

namespace rackdelay
{
namespace
{
float fadeCurve (int position) noexcept
{
    const float x = static_cast<float> (position) / static_cast<float> (DelayMemory::crossfadeTicks);
    return x * x * (3.0f - 2.0f * x);
}
}

int DelayMemory::clampDelay (int d) noexcept { return std::clamp (d, 0, hw::memoryWords - 1); }

void DelayMemory::reset() noexcept
{
    std::fill (words.begin(), words.end(), 0.0f);
    writeIndex = 0;
    setDelayWordsImmediately (requested);
    holdPosition = holding ? crossfadeTicks : 0;
}

void DelayMemory::setDelayWords (int newDelay) noexcept { requested = clampDelay (newDelay); }

void DelayMemory::setDelayWordsImmediately (int newDelay) noexcept
{
    requested = current = next = clampDelay (newDelay);
    fading = false;
    fadePosition = 0;
}

void DelayMemory::begin() noexcept
{
    ++writeIndex;
    const int target = holding ? hw::holdWords : requested;

    // A change during a fade waits for that fade to finish; the latest request wins.
    if (! fading && target != current)
    {
        next = target;
        fading = true;
        fadePosition = 0;
    }

    holdPosition = std::clamp (holdPosition + (holding ? 1 : -1), 0, crossfadeTicks);
}

void DelayMemory::write (float input) noexcept
{
    const float looped = at (hw::holdWords);
    const float word = holdPosition == 0               ? input
                     : holdPosition == crossfadeTicks ? looped
                                                       : input + fadeCurve (holdPosition) * (looped - input);
    words[writeIndex & (hw::memoryWords - 1)] = word;
}

float DelayMemory::read() noexcept
{
    if (! fading)
        return at (current);

    const float g = fadeCurve (++fadePosition);
    const float a = at (current), b = at (next);

    if (fadePosition == crossfadeTicks)
    {
        current = next;
        fading = false;
    }
    return a + g * (b - a);
}
} // namespace rackdelay
