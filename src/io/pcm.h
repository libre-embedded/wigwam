#pragma once

extern "C"
{
#include <alsa/asoundlib.h>
}
#include "coral/logging/macros.h"
#include "generated/enums/ChannelConfig.h"
#include "generated/enums/SampleFormat.h"
#include "generated/enums/SampleRate.h"

#ifndef SndErr
#define SndErr(err)                                                           \
    if (err < 0)                                                              \
    {                                                                         \
        CORAL_LOGGER.log("%s:%d %s\n", __FILE__, __LINE__,                    \
                         snd_strerror(err));                                  \
        return err;                                                           \
    }
#endif

#ifndef SndErrRet
#define SndErrRet(err)                                                        \
    if (err < 0)                                                              \
    {                                                                         \
        CORAL_LOGGER.log("%s:%d %s\n", __FILE__, __LINE__,                    \
                         snd_strerror(err));                                  \
        return;                                                               \
    }
#endif

#ifndef SndExit
#define SndExit(err)                                                          \
    if (err < 0)                                                              \
    {                                                                         \
        CORAL_LOGGER.log("%s:%d %s\n", __FILE__, __LINE__,                    \
                         snd_strerror(err));                                  \
        std::exit(EXIT_FAILURE);                                              \
    }
#endif

namespace Wigwam
{

int set_swparams(snd_pcm_t *handle, snd_pcm_sframes_t period_size,
                 snd_pcm_sframes_t buffer_size);

template <auto sample_rate = SampleRate_default,
          auto format = SampleFormat_default,
          auto channels = ChannelConfig_default>
int set_hwparams(snd_pcm_t *handle, snd_pcm_sframes_t &period_size,
                 snd_pcm_sframes_t &buffer_size,
                 unsigned int buffer_num_periods = 2,
                 unsigned int period_time_us = 4000)
{
    snd_pcm_hw_params_t *params;
    snd_pcm_hw_params_alloca(&params);

    /* choose all parameters */
    auto err = snd_pcm_hw_params_any(handle, params);
    SndErr(err);

    /* set hardware resampling */
    err = snd_pcm_hw_params_set_rate_resample(handle, params, 0);
    SndErr(err);

    /* set the interleaved read/write format */
    err = snd_pcm_hw_params_set_access(handle, params,
                                       SND_PCM_ACCESS_MMAP_INTERLEAVED);
    SndErr(err);

    /* set the sample format */
    err =
        snd_pcm_hw_params_set_format(handle, params, snd_pcm_format_t(format));
    SndErr(err);

    /* set the count of channels */
    err = snd_pcm_hw_params_set_channels(handle, params,
                                         std::to_underlying(channels));
    SndErr(err);

    /* set the stream rate */
    auto rrate = std::to_underlying(sample_rate);
    err = snd_pcm_hw_params_set_rate_near(handle, params, &rrate, 0);
    SndErr(err);

    LogReturnValIfNot(rrate == std::to_underlying(sample_rate), -EINVAL);

    /* set the buffer time */
    int dir;
    auto buffer_time_us = buffer_num_periods * period_time_us;
    err = snd_pcm_hw_params_set_buffer_time_near(handle, params,
                                                 &buffer_time_us, &dir);
    SndErr(err);

    snd_pcm_uframes_t size;
    err = snd_pcm_hw_params_get_buffer_size(params, &size);
    SndErr(err);
    buffer_size = size;

    /* set the period time */
    err = snd_pcm_hw_params_set_period_time_near(handle, params,
                                                 &period_time_us, &dir);
    SndErr(err);

    err = snd_pcm_hw_params_get_period_size(params, &size, &dir);
    SndErr(err);
    period_size = size;

    /* write the parameters to device */
    err = snd_pcm_hw_params(handle, params);
    SndErr(err);

    return 0;
}

} // namespace Wigwam
