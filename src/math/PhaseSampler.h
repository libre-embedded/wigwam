#pragma once

#include "generated/enums/SampleRate.h"
#include "generated/enums/WaveShape.h"
#include <cmath>

namespace Wigwam
{

template <auto _sample_rate = std::to_underlying(SampleRate_default),
          std::floating_point _float_t = double>
class PhaseSamplerBase
{
  public:
    static constexpr auto sample_rate = _sample_rate;
    using float_t = _float_t;
    static constexpr auto epsilon = std::numeric_limits<float_t>::epsilon();

    float_t angle_rad = {};
    float_t phase_time = {};
    float_t previous = {};
    uint16_t step_index = {};

    static constexpr auto tau = std::numbers::pi * 2.0;
    static constexpr auto step_dt = 1.0 / sample_rate;
    static constexpr auto step_rad = tau * step_dt;

    inline void reset(void)
    {
        angle_rad = {};
        phase_time = {};
    }

    inline void step(void)
    {
        angle_rad += step_rad;
        phase_time += step_dt;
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

        if (phase_time >= 1.0 and std::abs(result) <= epsilon)
        {
            angle_rad = std::fmod(angle_rad, tau);
            phase_time = std::fmod(phase_time, 1.0);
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

        auto result =
            (2.0 * std::floor(phase) - std::floor(2.0 * phase)) * 2.0 + 1.0;

        if (result != previous and previous != 0.0)
        {
            result = 0.0;
        }
        previous = result;

        return result;
    }

    inline auto sawtooth(decltype(angle_rad) frequency)
    {
        auto phase = phase_time * frequency;
        return 2.0 * (phase - std::floor(0.5 + phase));
    }
};
using PhaseSampler = PhaseSamplerBase<>;

} // namespace Wigwam
