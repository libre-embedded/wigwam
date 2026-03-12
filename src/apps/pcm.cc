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

#ifndef ESTRPIPE
#define ESTRPIPE ESPIPE
#endif

#ifndef SndErr
#define SndErr(err)                                                           \
    if (err < 0)                                                              \
    {                                                                         \
        CORAL_LOGGER.log("%s:%d %s\n", __FILE__, __LINE__,                    \
                         snd_strerror(err));                                  \
        return err;                                                           \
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

static const char *device = "hw:2,0"; /* playback device */
static constexpr snd_pcm_format_t format =
    SND_PCM_FORMAT_S16_LE;                  /* sample format */
static constexpr unsigned int channels = 2; /* count of channels */
static constexpr unsigned int rate = 48000; /* stream rate */

static unsigned int buffer_time = 500000; /* ring buffer length in us */
static unsigned int period_time = 100000; /* period time in us */
static double freq = 440;                 /* sinusoidal wave frequency in Hz */

static snd_pcm_sframes_t buffer_size;
static snd_pcm_sframes_t period_size;
static snd_output_t *output = NULL;

static void generate_sine(const snd_pcm_channel_area_t *areas,
                          snd_pcm_uframes_t offset, int count, double *_phase)
{
    static double max_phase = 2. * M_PI;
    double phase = *_phase;
    double step = max_phase * freq / (double)rate;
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

static int set_hwparams(snd_pcm_t *handle, snd_pcm_hw_params_t *params,
                        snd_pcm_access_t access)
{
    unsigned int rrate;
    snd_pcm_uframes_t size;
    int err, dir;

    /* choose all parameters */
    err = snd_pcm_hw_params_any(handle, params);
    SndErr(err);

    /* set hardware resampling */
    err = snd_pcm_hw_params_set_rate_resample(handle, params, 0);
    SndErr(err);

    /* set the interleaved read/write format */
    err = snd_pcm_hw_params_set_access(handle, params, access);
    SndErr(err);

    /* set the sample format */
    err = snd_pcm_hw_params_set_format(handle, params, format);
    SndErr(err);

    /* set the count of channels */
    err = snd_pcm_hw_params_set_channels(handle, params, channels);
    SndErr(err);

    /* set the stream rate */
    rrate = rate;
    err = snd_pcm_hw_params_set_rate_near(handle, params, &rrate, 0);
    SndErr(err);

    LogReturnValIfNot(rrate == rate, -EINVAL);

    /* set the buffer time */
    err = snd_pcm_hw_params_set_buffer_time_near(handle, params, &buffer_time,
                                                 &dir);
    SndErr(err);

    err = snd_pcm_hw_params_get_buffer_size(params, &size);
    SndErr(err);
    buffer_size = size;

    /* set the period time */
    err = snd_pcm_hw_params_set_period_time_near(handle, params, &period_time,
                                                 &dir);
    SndErr(err);

    err = snd_pcm_hw_params_get_period_size(params, &size, &dir);
    SndErr(err);
    period_size = size;

    /* write the parameters to device */
    err = snd_pcm_hw_params(handle, params);
    SndErr(err);

    return 0;
}

static int set_swparams(snd_pcm_t *handle, snd_pcm_sw_params_t *swparams)
{
    int err;

    /* get the current swparams */
    err = snd_pcm_sw_params_current(handle, swparams);
    SndErr(err);

    /* start the transfer when the buffer is almost full: */
    /* (buffer_size / avail_min) * avail_min */
    err = snd_pcm_sw_params_set_start_threshold(
        handle, swparams, (buffer_size / period_size) * period_size);
    SndErr(err);

    /* allow the transfer when at least period_size samples can be processed */
    /* or disable this mechanism when period event is enabled (aka interrupt
     * like style processing) */
    err = snd_pcm_sw_params_set_avail_min(handle, swparams, period_size);
    SndErr(err);

    /* write the parameters to the playback device */
    err = snd_pcm_sw_params(handle, swparams);
    SndErr(err);

    return 0;
}

/*
 *   Underrun and suspend recovery
 */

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

/*
 *   Transfer method - asynchronous notification
 */

struct async_private_data
{
    signed short *samples;
    snd_pcm_channel_area_t *areas;
    double phase;
};

/*
 *   Transfer method - asynchronous notification + direct write
 */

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
        if (avail < period_size)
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
        size = period_size;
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
            generate_sine(my_areas, offset, frames, &data->phase);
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

static int async_direct_loop(snd_pcm_t *handle,
                             signed short *samples ATTRIBUTE_UNUSED,
                             snd_pcm_channel_area_t *areas ATTRIBUTE_UNUSED)
{
    struct async_private_data data;
    snd_async_handler_t *ahandler;
    const snd_pcm_channel_area_t *my_areas;
    snd_pcm_uframes_t offset, frames;
    snd_pcm_sframes_t commitres;

    data.samples =
        NULL; /* we do not require the global sample area for direct write */
    data.areas =
        NULL; /* we do not require the global areas for direct write */
    data.phase = 0;

    auto err = snd_async_add_pcm_handler(&ahandler, handle,
                                         async_direct_callback, &data);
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
        generate_sine(my_areas, offset, frames, &data.phase);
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
    auto err = snd_output_stdio_attach(&output, stdout, 0);
    SndErr(err);

    CORAL_LOGGER.log("Stream parameters are %uHz, %s, %u channels\n", rate,
                     snd_pcm_format_name(format), channels);

    snd_pcm_t *handle;
    err = snd_pcm_open(&handle, device, SND_PCM_STREAM_PLAYBACK, 0);
    SndErr(err);

    snd_pcm_hw_params_t *hwparams;
    snd_pcm_hw_params_alloca(&hwparams);
    err = set_hwparams(handle, hwparams, SND_PCM_ACCESS_MMAP_INTERLEAVED);
    SndErr(err);

    snd_pcm_sw_params_t *swparams;
    snd_pcm_sw_params_alloca(&swparams);
    err = set_swparams(handle, swparams);
    SndErr(err);

    snd_pcm_dump(handle, output);

    auto phys_width = snd_pcm_format_physical_width(format);
    signed short *samples =
        (short int *)malloc((period_size * channels * phys_width) / 8);
    LogReturnValIfNot(samples, EXIT_FAILURE);

    snd_pcm_channel_area_t *areas = (snd_pcm_channel_area_t *)calloc(
        channels, sizeof(snd_pcm_channel_area_t));
    LogReturnValIfNot(areas, EXIT_FAILURE);
    for (unsigned int chn = 0; chn < channels; chn++)
    {
        areas[chn].addr = samples;
        areas[chn].first = chn * phys_width;
        areas[chn].step = channels * phys_width;
    }

    LogReturnValIf(async_direct_loop(handle, samples, areas), EXIT_FAILURE);

    /* because all other work is done in the signal handler,
       suspend the process */
    while (1)
    {
        // todo - handle ctrl-c
        sleep(1);
    }

    free(areas);
    free(samples);
    snd_pcm_close(handle);

    return 0;
}
