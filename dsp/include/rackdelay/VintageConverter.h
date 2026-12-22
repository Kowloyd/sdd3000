#pragma once
#include "HardwareReference.h"
#include <algorithm>
#include <cmath>

namespace rackdelay
{
enum class ConverterMode { original, clean };

/** The original's "13-bit" conversion: a 12-bit A/D and D/A inside a two-range attenuator.

    A comparator pair tests every sample against +/-3.10 V. Quiet samples go to the 12-bit
    converter directly; louder ones are divided by 4.01 first, and the range bit is stored
    with the word so that the output side can undo it. Quantisation steps are therefore four
    times finer for quiet samples, changing within one waveform rather than as a companding
    envelope. There is no "breathing", and nothing here is a generic bit reduction.

    Voltages are those at the sample-and-hold. [ESTIMATE] converters and dividers are ideal:
    no DNL, comparator offset or settling error is modelled, as none is documented.          */
class VintageConverter
{
public:
    struct Word { int code; bool attenuated; };

    static Word encode (float volts) noexcept
    {
        const bool attenuated = std::abs (volts) > static_cast<float> (hw::rangeThreshold);
        const float scale = attenuated ? coarseScale : fineScale;
        const int code = static_cast<int> (std::lround (volts * scale));
        return { std::clamp (code, -hw::adcCodes / 2, hw::adcCodes / 2 - 1), attenuated };
    }

    static float decode (Word w) noexcept
    {
        return static_cast<float> (w.code) * (w.attenuated ? coarseStep : fineStep);
    }

    static constexpr float fineStep   = static_cast<float> (hw::adcStep / hw::adcBufferGain);
    static constexpr float coarseStep = static_cast<float> (hw::adcStep / hw::adcBufferGain * hw::rangeDivider);

private:
    static constexpr float fineScale = 1.0f / fineStep, coarseScale = 1.0f / coarseStep;
};
} // namespace rackdelay
