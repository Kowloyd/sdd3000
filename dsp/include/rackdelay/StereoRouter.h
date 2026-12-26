#pragma once
#include "LinearSmoother.h"

namespace rackdelay
{
/** How the unit's rear outputs are used. The original is mono, so every mode except `stereo`
    first sums a stereo input to mono, as a mixer's send would.                             */
enum class OutputMode
{
    stereo,        ///< extension: an independent signal path per channel, each on its own +MIX
    mono,          ///< +MIX on both sides
    directAndMix,  ///< owner's manual "Stereo A": DIRECT left, +MIX right. Safe in mono
    plusAndMinus   ///< owner's manual "Stereo B": +MIX left, -MIX right. The effect cancels in mono
};

/** Turns each path's direct and effect signals into the left and right output mixes.

    Every mode is only a set of gains, and only the gains move, so changing mode, BALANCE,
    INV or BYPASS never clicks. No widening, decorrelation or extra delay is added.       */
class StereoRouter
{
public:
    struct Path { float direct = 0.0f, effect = 0.0f; };

    void prepare (double sampleRate) noexcept
    {
        for (auto* g : { &leftDirect, &leftEffect, &rightDirect, &rightEffect, &ownDirect, &ownEffect, &summing })
            g->prepare (sampleRate, 0.02);
    }

    void reset() noexcept
    {
        for (auto* g : { &leftDirect, &leftEffect, &rightDirect, &rightEffect, &ownDirect, &ownEffect, &summing })
            g->snapToTarget();
    }

    /** `inverted` is OUTPUT INV. It acts on +MIX only: -MIX is always the difference. */
    void set (OutputMode mode, float balance, bool inverted) noexcept
    {
        const float direct = 1.0f - balance;
        const float plus = inverted ? -balance : balance;
        const bool own = mode == OutputMode::stereo;
        const bool minus = mode == OutputMode::plusAndMinus;
        const bool directOut = mode == OutputMode::directAndMix;

        leftDirect.setTarget (directOut ? 1.0f : direct);
        leftEffect.setTarget (directOut ? 0.0f : plus);
        rightDirect.setTarget (own ? 0.0f : direct);
        rightEffect.setTarget (own ? 0.0f : (minus ? -balance : plus));
        ownDirect.setTarget (own ? direct : 0.0f);
        ownEffect.setTarget (own ? plus : 0.0f);
        summing.setTarget (own ? 0.0f : 0.5f);
    }

    /** Stereo input to what each path hears. */
    void sumInput (float& left, float& right) noexcept
    {
        const float s = summing.next();
        const float difference = s * (right - left);
        left += difference;
        right -= difference;
    }

    /** `first` is the unit itself; `second` is the right channel's own path in stereo mode. */
    void mix (const Path& first, const Path& second, float& left, float& right) noexcept
    {
        left = first.direct * leftDirect.next() + first.effect * leftEffect.next();
        right = first.direct * rightDirect.next() + first.effect * rightEffect.next()
              + second.direct * ownDirect.next() + second.effect * ownEffect.next();
    }

private:
    LinearSmoother leftDirect, leftEffect, rightDirect, rightEffect, ownDirect, ownEffect, summing;
};
} // namespace rackdelay
