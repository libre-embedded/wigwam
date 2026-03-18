#pragma once

#include "generated/enums/SampleRate.h"
#include "generated/enums/WaveShape.h"
#include <cmath>

namespace Wigwam
{

template <auto sample_rate = std::to_underlying(SampleRate_default)>
class PhaseSamplerBase
{
  public:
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

    inline auto wave(WaveShape shape, decltype(value) frequency)
    {
        auto result = 0.0;

        switch (shape)
        {
        case WaveShape::SINE:
            result = sin(frequency);
            break;
        case WaveShape::TRIANGLE:
            result = triangle(frequency);
            break;
        case WaveShape::SQUARE:
            result = square(frequency);
            break;
        case WaveShape::SAWTOOTH:
            result = sawtooth(frequency);
            break;
        default:
            break;
        }

        return result;
    }

  protected:
    inline auto sin(decltype(value) frequency)
    {
        return std::sin(frequency * value);
    }

    inline auto triangle(decltype(value) frequency)
    {
        auto phase = (value / (2.0 * std::numbers::pi)) * frequency;
        return 2.0 * std::abs(2.0 * (phase - std::floor(0.5 + phase))) - 1;
    }

    inline auto square(decltype(value) frequency)
    {
        auto phase = (value / (2.0 * std::numbers::pi)) * frequency;
        return (2.0 * std::floor(phase) - std::floor(2.0 * phase)) * 2.0 + 1.0;
    }

    inline auto sawtooth(decltype(value) frequency)
    {
        auto phase = (value / (2.0 * std::numbers::pi)) * frequency;
        return 2.0 * (phase - std::floor(0.5 + phase));
    }
};
using PhaseSampler = PhaseSamplerBase<>;

} // namespace Wigwam
