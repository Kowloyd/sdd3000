#pragma once
#include <algorithm>

namespace rackdelay
{
/** Linear parameter ramp that lands exactly on its target. */
class LinearSmoother
{
public:
    void prepare (double sampleRate, double seconds) noexcept
    {
        length = std::max (1, static_cast<int> (sampleRate * seconds));
        snapToTarget();
    }

    void snapToTarget() noexcept { snapTo (target); }

    void snapTo (float value) noexcept
    {
        value_ = target = value;
        remaining = 0;
    }

    void setTarget (float value) noexcept
    {
        if (value == target)
            return;
        target = value;
        remaining = length;
        step = (target - value_) / static_cast<float> (length);
    }

    float next() noexcept
    {
        if (remaining > 0)
            value_ = --remaining == 0 ? target : value_ + step;
        return value_;
    }

private:
    float value_ = 0.0f, target = 0.0f, step = 0.0f;
    int length = 1, remaining = 0;
};
} // namespace rackdelay
