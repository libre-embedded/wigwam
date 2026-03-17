#pragma once

#include "generated/enums/SampleRate.h"
#include <cmath>

namespace Wigwam
{

template <auto sample_rate = std::to_underlying(SampleRate_default)>
struct PhaseSamplerBase
{
    double value = {};

    static constexpr auto max_phase = std::numbers::pi * 2;
    static constexpr auto step_rad = max_phase / sample_rate;

    inline void step(void)
    {
        value += step_rad;
        if (value >= max_phase)
        {
            value -= max_phase;
        }
    }

    inline auto sin(decltype(value) frequency)
    {
        return std::sin(frequency * value);
    }
};
using PhaseSampler = PhaseSamplerBase<>;

} // namespace Wigwam
