#pragma once

#include "PhaseSampler.h"
#include "generated/structs/Audio.h"
#include "generated/structs/PcmControl.h"
#include <algorithm> // for octave clamp
#include <array>
#include <cmath>

namespace Wigwam
{

template <std::integral raw_sample_t> class WaveformSynth
{
  public:
    template <class T> using audio_array = std::array<T, Audio::sample_length>;
    using SamplePoints = audio_array<raw_sample_t>;
    SamplePoints points;

    /* Control structures. */
    PcmControl *controls;

    inline void update(void)
    {
        static_assert(std::is_signed_v<raw_sample_t>);

        for (auto chn = 0u; chn < points.size(); chn++)
        {
            points[chn] = std::clamp(get_point(chn), -1.0, 1.0) *
                          std::numeric_limits<raw_sample_t>::max();
        }
        phase.step();
    }

  protected:
    bool prev_enable = false;
    PhaseSampler phase;
    PhaseSampler::float_t prev_point;
    bool do_decay = false;

    static constexpr auto middle_c_hz = 261.625565;

    /**
     * 1. Note Ratio Table (Essential 12TET math)
     * These are 2^(n/12) for n = 0 to 11.
     * 48-byte table(12 floats * 4 bytes)
     */
    static constexpr std::array<double, 12> twelve_tet = {
        1.0,       1.0594631, 1.1224620, 1.1892071, 1.2599211, 1.3348398,
        1.4142136, 1.4983071, 1.5874011, 1.6817928, 1.7817974, 1.8877486};

    /**
     * 1. Clamp to human hearing: C0 (offset -4) to C10 (offset +6)
     * C0 is ~16Hz, C10 is ~16.7kHz. Beyond this is largely inaudible.
     * branchless clamping
     * 2. Compute base frequency for the 4th octave (Middle C)
     * 3. Hardware-level octave shift (Fastest possible power-of-two)
     * std::ldexp scales base_f by 2^safe_octave
     */
    inline auto get_frequency(Note note, int8_t octave_offset)
    {
        return std::ldexp(middle_c_hz * twelve_tet[std::to_underlying(note)],
                          std::clamp<int8_t>(octave_offset, -4, 6));
    }

    inline auto get_point(unsigned int channel)
    {
        auto result = 0.0;

        if (controls->enable)
        {
            if (controls->enable != prev_enable)
            {
                phase.reset();
            }

            result = phase.wave(
                controls->shape[channel],
                get_frequency(controls->note, controls->octave_offset));

            do_decay = false;
        }
        else if (controls->enable != prev_enable)
        {
            do_decay = true;
        }

        if (do_decay)
        {
            if (std::abs(prev_point) <= PhaseSampler::epsilon)
            {
                do_decay = false;
            }
            else
            {
                result = std::abs(prev_point) * 0.99995;
            }
        }

        prev_enable = controls->enable;
        prev_point = result;

        return result;
    }
};

} // namespace Wigwam
