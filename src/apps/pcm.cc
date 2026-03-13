extern "C"
{
#include <alsa/asoundlib.h>
#include <errno.h>
#include <getopt.h>
#include <math.h>
#include <sched.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
}
#include "coral/logging/macros.h"
#include "io/pcm.h"

#ifndef ESTRPIPE
#define ESTRPIPE ESPIPE
#endif

template <auto sample_rate = Wigwam::default_sample_rate,
          auto format = Wigwam::default_format,
          auto channels = Wigwam::default_channels>
static void generate_sine(const snd_pcm_channel_area_t *areas,
                          snd_pcm_uframes_t offset, int count, double *_phase)
{
    static double max_phase = 2. * M_PI;
    double phase = *_phase;
    double step = max_phase * 440 / (double)sample_rate;
    unsigned char *samples[channels];
    int steps[channels];
    unsigned int chn;
    int format_bits = snd_pcm_format_width(format);
    unsigned int maxval = (1 << (format_bits - 1)) - 1;
    int bps = format_bits / 8; /* bytes per sample */

    /* verify and prepare the contents of areas */
    for (chn = 0; chn < channels; chn++)
    {
        auto modulo = areas[chn].first % 8;
        LogExitIf(modulo, EXIT_FAILURE);

        samples[chn] = /*(signed short *)*/ (
            ((unsigned char *)areas[chn].addr) + (areas[chn].first / 8));

        modulo = areas[chn].step % 16;
        LogExitIf(modulo, EXIT_FAILURE);

        steps[chn] = areas[chn].step / 8;
        samples[chn] += offset * steps[chn];
    }

    /* fill the channel areas */
    while (count-- > 0)
    {
        int res, i;
        res = sin(phase) * maxval;

        for (chn = 0; chn < channels; chn++)
        {
            for (i = 0; i < bps; i++)
            {
                *(samples[chn] + i) = (res >> i * 8) & 0xff;
            }
            samples[chn] += steps[chn];
        }

        phase += step;
        if (phase >= max_phase)
        {
            phase -= max_phase;
        }
    }

    *_phase = phase;
}

static int xrun_recovery(snd_pcm_t *handle, int err)
{
    CORAL_LOGGER.log("stream recovery\n");

    if (err == -EPIPE)
    { /* under-run */
        err = snd_pcm_prepare(handle);
        if (err < 0)
            CORAL_LOGGER.log(
                "Can't recovery from underrun, prepare failed: %s\n",
                snd_strerror(err));
        return 0;
    }
    else if (err == -ESTRPIPE)
    {
        while ((err = snd_pcm_resume(handle)) == -EAGAIN)
            sleep(1); /* wait until the suspend flag is released */
        if (err < 0)
        {
            err = snd_pcm_prepare(handle);
            if (err < 0)
                CORAL_LOGGER.log(
                    "Can't recovery from suspend, prepare failed: %s\n",
                    snd_strerror(err));
        }
        return 0;
    }
    return err;
}

struct async_private_data
{
    signed short *samples;
    snd_pcm_channel_area_t *areas;
    double phase;
    snd_pcm_sframes_t period_size;
};

static void async_direct_callback(snd_async_handler_t *ahandler)
{
    snd_pcm_t *handle = snd_async_handler_get_pcm(ahandler);
    struct async_private_data *data =
        (struct async_private_data *)snd_async_handler_get_callback_private(
            ahandler);
    const snd_pcm_channel_area_t *my_areas;
    snd_pcm_uframes_t offset, frames, size;
    snd_pcm_sframes_t avail, commitres;
    snd_pcm_state_t state;
    int first = 0, err;

    while (1)
    {
        state = snd_pcm_state(handle);

        if (state == SND_PCM_STATE_XRUN)
        {
            err = xrun_recovery(handle, -EPIPE);
            SndExit(err);
            first = 1;
        }
        else if (state == SND_PCM_STATE_SUSPENDED)
        {
            err = xrun_recovery(handle, -ESTRPIPE);
            SndExit(err);
        }

        avail = snd_pcm_avail_update(handle);
        if (avail < 0)
        {
            err = xrun_recovery(handle, avail);
            SndExit(err);
            first = 1;
            continue;
        }
        if (avail < data->period_size)
        {
            if (first)
            {
                first = 0;
                err = snd_pcm_start(handle);
                SndExit(err);
            }
            else
            {
                break;
            }
            continue;
        }
        size = data->period_size;
        while (size > 0)
        {
            frames = size;
            err = snd_pcm_mmap_begin(handle, &my_areas, &offset, &frames);
            if (err < 0)
            {
                err = xrun_recovery(handle, err);
                SndExit(err);
                first = 1;
            }
            generate_sine<>(my_areas, offset, frames, &data->phase);
            commitres = snd_pcm_mmap_commit(handle, offset, frames);
            if (commitres < 0 || (snd_pcm_uframes_t)commitres != frames)
            {
                err =
                    xrun_recovery(handle, commitres >= 0 ? -EPIPE : commitres);
                SndExit(err);
                first = 1;
            }
            size -= frames;
        }
    }
}

static int async_direct_loop(snd_pcm_t *handle, snd_pcm_sframes_t period_size,
                             struct async_private_data *priv_data)
{
    snd_async_handler_t *ahandler;
    const snd_pcm_channel_area_t *my_areas;
    snd_pcm_uframes_t offset, frames;
    snd_pcm_sframes_t commitres;

    priv_data->samples =
        NULL; /* we do not require the global sample area for direct write */
    priv_data->areas =
        NULL; /* we do not require the global areas for direct write */
    priv_data->phase = 0;
    priv_data->period_size = period_size;

    auto err = snd_async_add_pcm_handler(&ahandler, handle,
                                         async_direct_callback, priv_data);
    SndErr(err);

    /* fill entire buffer to start */
    auto avail = snd_pcm_avail_update(handle);
    SndErr(avail);
    while (avail > 0)
    {
        frames = period_size;
        err = snd_pcm_mmap_begin(handle, &my_areas, &offset, &frames);
        if (err < 0)
        {
            err = xrun_recovery(handle, err);
            SndErr(err);
        }
        generate_sine<>(my_areas, offset, frames, &priv_data->phase);
        commitres = snd_pcm_mmap_commit(handle, offset, frames);
        if (commitres < 0 || (snd_pcm_uframes_t)commitres != frames)
        {
            err = xrun_recovery(handle, commitres >= 0 ? -EPIPE : commitres);
            SndErr(err);
        }
        avail -= frames;
    }

    err = snd_pcm_start(handle);
    SndErr(err);

    return 0;
}

int main([[maybe_unused]] int argc, [[maybe_unused]] char *argv[])
{
    snd_output_t *output = NULL;
    auto err = snd_output_stdio_attach(&output, stdout, 0);
    SndErr(err);

    snd_pcm_t *handle;
    err = snd_pcm_open(&handle, "hw:2,0", SND_PCM_STREAM_PLAYBACK, 0);
    SndErr(err);

    snd_pcm_sframes_t buffer_size;
    snd_pcm_sframes_t period_size;
    err = Wigwam::set_hwparams<>(handle, period_size, buffer_size);
    SndErr(err);

    err = Wigwam::set_swparams(handle, period_size, buffer_size);
    SndErr(err);

    snd_pcm_dump(handle, output);

    struct async_private_data data;
    LogReturnValIf(async_direct_loop(handle, period_size, &data),
                   EXIT_FAILURE);

    while (1)
    {
        sleep(1);
    }

    snd_pcm_close(handle);

    return 0;
}
