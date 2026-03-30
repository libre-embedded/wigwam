#include "pcm.h"

namespace Wigwam
{

int set_swparams(snd_pcm_t *handle, snd_pcm_sframes_t period_size,
                 snd_pcm_sframes_t buffer_size)
{
    snd_pcm_sw_params_t *swparams;
    snd_pcm_sw_params_alloca(&swparams);

    /* get the current swparams */
    auto err = snd_pcm_sw_params_current(handle, swparams);
    SndErr(err);

    /* start the transfer when the buffer is almost full: */
    /* (buffer_size / avail_min) * avail_min */
    err = snd_pcm_sw_params_set_start_threshold(
        handle, swparams, (buffer_size / period_size) * period_size);
    SndErr(err);

    err = snd_pcm_sw_params_set_tstamp_mode(handle, swparams,
                                            SND_PCM_TSTAMP_ENABLE);
    SndErr(err);

    /* allow the transfer when at least period_size samples can be processed */
    /* or disable this mechanism when period event is enabled (aka interrupt
     * like style processing) */
    err = snd_pcm_sw_params_set_avail_min(handle, swparams, period_size);
    SndErr(err);

    // err = snd_pcm_sw_params_set_silence_size(handle, swparams, 2000);
    // SndErr(err);

    /* write the parameters to the playback device */
    err = snd_pcm_sw_params(handle, swparams);
    SndErr(err);

    return 0;
}

} // namespace Wigwam
