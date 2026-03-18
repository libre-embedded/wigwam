#pragma once

#include "PhaseSampler.h"
#include "generated/structs/Audio.h"
#include "generated/structs/PcmControl.h"

namespace Wigwam
{

template <std::integral raw_sample_t> class WaveformSynth
{
  public:
    template <class T> using audio_array = std::array<T, Audio::sample_length>;
    using SamplePoints = audio_array<raw_sample_t>;
    SamplePoints points;

    /* Control structures. */
    PcmControl *pcm_control;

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
    PhaseSampler phase;

    inline auto get_frequency(Note note, int8_t octave_offset)
    {
        (void)note;
        (void)octave_offset;
        /* todo: use parameters to compute value instead */
        return pcm_control->frequency;
    }

    inline auto get_point(unsigned int channel)
    {
        auto result = 0.0;

        (void)channel;

        if (pcm_control->enable)
        {
            result = phase.wave(
                pcm_control->shape,
                get_frequency(pcm_control->note, pcm_control->octave_offset));
        }

        return result;
    }
};

} // namespace Wigwam
