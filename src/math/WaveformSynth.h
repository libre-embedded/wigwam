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
    // add enum selecting a wave type + generic entry method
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

    inline auto get_point(unsigned int channel)
    {
        auto result = 0.0;

        // add business logic / controls
        (void)channel;
        if (true)
        {
            result = phase.sin(pcm_control->frequency);
        }

        return result;
    }
};

} // namespace Wigwam
