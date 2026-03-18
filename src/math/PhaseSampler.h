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
    double angle_rad = {};
    double phase_time = {};

    static constexpr auto tau = std::numbers::pi * 2.0;
    static constexpr auto step_dt = 1.0 / sample_rate;
    static constexpr auto step_rad = tau * step_dt;

    inline void step(void)
    {
        angle_rad += step_rad;
        if (angle_rad >= tau)
        {
            angle_rad -= tau;
        }
        phase_time += step_dt;
        if (phase_time >= 1.0)
        {
            phase_time -= 1.0;
        }
    }

    inline auto wave(WaveShape shape, decltype(angle_rad) frequency)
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
    inline auto sin(decltype(angle_rad) frequency)
    {
        return std::sin(frequency * angle_rad);
    }

    inline auto triangle(decltype(angle_rad) frequency)
    {
        auto phase = phase_time * frequency;
        return 2.0 * std::abs(2.0 * (phase - std::floor(0.5 + phase))) - 1;
    }

    inline auto square(decltype(angle_rad) frequency)
    {
        auto phase = phase_time * frequency;
        return (2.0 * std::floor(phase) - std::floor(2.0 * phase)) * 2.0 + 1.0;
    }

    inline auto sawtooth(decltype(angle_rad) frequency)
    {
        auto phase = phase_time * frequency;
        return 2.0 * (phase - std::floor(0.5 + phase));
    }
};
using PhaseSampler = PhaseSamplerBase<>;

} // namespace Wigwam
