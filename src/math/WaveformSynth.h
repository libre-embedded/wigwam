#pragma once

#include "PhaseSampler.h"
#include "generated/enums/FrameRate.h"
#include "generated/structs/Audio.h"
#include "generated/structs/AudioFrameData.h"
#include "generated/structs/PcmControl.h"
#include <algorithm> // for octave clamp
#include <array>
#include <cmath>
#include <random>

namespace Wigwam
{

template <class T> using audio_array = std::array<T, Audio::sample_length>;

struct Rng
{
    Rng() : rd(), gen(rd()), dis(-1.0, 1.0)
    {
    }
    std::random_device rd;
    std::mt19937 gen;
    std::uniform_real_distribution<> dis;
};

template <std::integral raw_sample_t,
          auto frame_rate = std::to_underlying(FrameRate_default)>
class WaveformSynth
{
  public:
    audio_array<raw_sample_t> points;

    /* Control structures. */
    PcmControl *controls;

    /* Frame analysis. */
    using float_t = PhaseSampler::float_t;
    static constexpr auto num_points = PhaseSampler::sample_rate / frame_rate;
    using frame_points_t = std::array<float_t, num_points>;
    audio_array<frame_points_t> frame_points;
    uint16_t frame_index = 0;
    Rng rng;

    struct ChannelData
    {
        decltype(std::declval<AudioChannelData>().peak) peak;
        decltype(std::declval<AudioChannelData>().clip) clip;
    };
    audio_array<ChannelData> channel_data;

    static inline float_t apply_gain(float_t value, float_t gain_db,
                                     float_t base = 10.0)
    {
        //  convert dB(log) to linear (scalar)
        return value * std::pow(base, (gain_db / (2 * base)));
    }

    static constexpr double inv_samples =
        1.0 / static_cast<double>(num_points);

    /**
     * Performs frame-level analysis using RMS, balance math
     */
    void analyze(AudioFrameData &output)
    {
        double sum_all_vols = 0.0;

        for (auto i = 0u; i < AudioFrameData::channel_length; i++)
        {
            double sum_sq = 0.0;
            const auto &samples = frame_points[i];

            // RMS: sum of squares reflects percieved loudness better than
            // peaks.
            for (const double sample : samples)
            {
                sum_sq += sample * sample;
            }

            output.channel[i].volume = std::sqrt(sum_sq * inv_samples);
            sum_all_vols += output.channel[i].volume;
        }

        /* Calculate global metrics. */
        output.volume =
            sum_all_vols / static_cast<double>(AudioFrameData::channel_length);

        // Basic L/R balance calculation
        // todo: use alsa to determine true L/R channel mapping
        const double L = output.channel[1].volume;
        const double R = output.channel[0].volume;
        // todo: use volume as scalar for final balance (avoid balance swings
        //       at low volume)
        output.balance = (R - L) / (R + L + PhaseSampler::epsilon);
    }

    class PhononState
    {
      public:
        PhononState(const Phonon &_phonon)
        {
            phonon = _phonon;
            auto period = (1.0 / phonon.frequency);
            num_points = (period * std::ceil(phonon.duration / period)) *
                         PhaseSampler::sample_rate;
        }

        float_t value(unsigned int channel)
        {
            (void)channel;
            return apply_gain(phase.wave(phonon.shape, phonon.frequency),
                              phonon.gain_db);
        }

        bool decrement(void)
        {
            auto result = --num_points == 0;
            phase.step();
            return result;
        }

        Phonon phonon;
        float_t period;
        uint32_t num_points;
        PhaseSampler phase = {};
    };

    std::vector<PhononState> phonon_v;

    inline void handle_phonon(const Phonon &phonon)
    {
        phonon_v.emplace_back(phonon);
    }

    inline bool update(AudioFrameData &frame_data)
    {
        static_assert(std::is_signed_v<raw_sample_t>);
        static constexpr double raw_max =
            static_cast<double>(std::numeric_limits<raw_sample_t>::max());

        /* Update channels. */
        for (auto chn = 0u; chn < points.size(); chn++)
        {
            auto &chan = channel_data[chn];
            auto raw = get_point(chn);

            /* Handle phonons. */
            for (auto &phonon : phonon_v)
            {
                raw += phonon.value(chn);
            }

            /* Apply gain. */
            raw = apply_gain(raw, controls->gain_db);

            /* Peak and clip detection (Branchless). */
            auto raw_abs = std::abs(raw);

            // Uses a bitwise OR:
            // once it becomes true, it stays true for rest of frame.
            chan.clip |= (raw_abs > 1.0);

            // Most compilers turn std::max into a single 'maxsd' CPU
            // instruction.
            chan.peak = std::max(raw_abs, chan.peak);

            /* Finalize point. */
            auto &frame = frame_points[chn];
            auto point = std::clamp(raw, -1.0, 1.0);
            frame[frame_index] = point;
            // apparently ints sound better to hardware
            points[chn] = static_cast<raw_sample_t>(point * raw_max);
            channels[chn].phase.step();
        }

        /* Decrement points and remove completed phonons. */
        for (auto it = phonon_v.begin(); it != phonon_v.end();)
        {
            if (it->decrement())
            {
                it = phonon_v.erase(it);
            }
            else
            {
                ++it;
            }
        }

        /* Do analysis. */
        auto result = ++frame_index == frame_points[0].size();
        if (result)
        {
            /* Forward some parameters. */
            for (auto i = 0u; i < channel_data.size(); i++)
            {
                auto &chan = channel_data[i];
                frame_data.channel[i].peak = chan.peak;
                frame_data.channel[i].clip = chan.clip;
            }

            analyze(frame_data);

            /* Reset tracking state. */
            for (auto i = 0u; i < channel_data.size(); i++)
            {
                auto &chan = channel_data[i];
                chan.peak = 0.0;
                chan.clip = false;
            }
            frame_index = 0;
        }
        return result;
    }

  protected:
    struct ChannelControl
    {
        bool prev_enable;
        bool do_decay;
        PhaseSampler phase;
        PhaseSampler::float_t prev_point;
    };
    audio_array<ChannelControl> channels = {};

    /* based on 432, add a tuning enum? */
    static constexpr auto middle_a_hz = 216.0;

    static constexpr std::array<float_t, 12> twelve_tet = {
        1.0,
        std::pow(2, 1 / 12),
        std::pow(2, 2 / 12),
        std::pow(2, 3 / 12),
        std::pow(2, 4 / 12),
        std::pow(2, 5 / 12),
        std::pow(2, 6 / 12),
        std::pow(2, 7 / 12),
        std::pow(2, 8 / 12),
        std::pow(2, 9 / 12),
        std::pow(2, 10 / 12),
        std::pow(2, 11 / 12)};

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
        return std::ldexp(middle_a_hz * twelve_tet[std::to_underlying(note)],
                          std::clamp<int8_t>(octave_offset, -4, 6));
    }

    inline auto get_point(unsigned int channel)
    {
        auto result = 0.0;

        auto &ctl = controls->channel[channel];
        auto &state = channels[channel];

        if (ctl.enable)
        {
            if (not state.prev_enable)
            {
                state.phase.reset();
            }

            result = apply_gain(
                state.phase.wave(ctl.shape,
                                 get_frequency(ctl.note, ctl.octave_offset)),
                ctl.gain_db);

            state.do_decay = false;
        }
        else if (state.prev_enable)
        {
            state.do_decay = true;
        }

        if (state.do_decay)
        {
            result = state.prev_point * 0.9995;
            state.do_decay = std::abs(result) > PhaseSampler::epsilon;
        }

        state.prev_enable = ctl.enable;
        state.prev_point = result;

        return result;
    }
};

} // namespace Wigwam
