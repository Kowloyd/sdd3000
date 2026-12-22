#pragma once
#include "HardwareReference.h"
#include "OversampledShaper.h"

namespace rackdelay
{
/** Output amplifier: fixed gain, then the +21 dBm maximum level as a hard supply limit. */
class AnalogOutputStage
{
public:
    static constexpr int latency = OversampledShaper::latency;

    void reset() noexcept { shaper.reset(); }

    float process (float volts) noexcept
    {
        return shaper.process (volts * static_cast<float> (hw::outputGain), SupplyLimit { hw::opAmpSwing });
    }

private:
    OversampledShaper shaper;
};
} // namespace rackdelay
