#include "io/pcm.h"
#include "WigwamApp.h"
#include "generated/custom/struct_receiver.h"
#include "io/net/EpollDgram.h"
#include "pcm.h"
#include <cmath>

#ifndef ESTRPIPE
#define ESTRPIPE ESPIPE
#endif

namespace Wigwam
{

static constexpr auto max_phase = std::numbers::pi * 2;

static constexpr std::size_t PcmMtu = 8192;
using PcmEpollDgram = EpollDgram<PcmMtu, 4>;

struct async_private_data
{
    Coral::MessageBuffer<PcmMtu> buffer;
    byte_array<PcmMtu> flat;
    snd_pcm_status_t *status;
    PcmEpollDgram *conn = nullptr;
    PcmControl *pcm_control;
    double phase = 0.0;
};

template <auto sample_rate = Wigwam::default_sample_rate,
          auto channels = Wigwam::default_channels>
static void generate_sine_int16(const snd_pcm_channel_area_t *areas,
                                struct async_private_data *priv,
                                snd_pcm_uframes_t offset, int count)
{
    /* verify and prepare the contents of areas */
    unsigned char *samples[channels];
    int steps[channels];
    unsigned int chn;
    for (chn = 0; chn < channels; chn++)
    {
        auto modulo = areas[chn].first % 8;
        LogExitIf(modulo, EXIT_FAILURE);

        samples[chn] =
            (((unsigned char *)areas[chn].addr) + (areas[chn].first / 8));

        modulo = areas[chn].step % 16;
        LogExitIf(modulo, EXIT_FAILURE);

        steps[chn] = areas[chn].step / 8;
        samples[chn] += offset * steps[chn];
    }

    /* fill the channel areas */
    double phase = priv->phase;
    double step = max_phase * priv->pcm_control->frequency / sample_rate;

    if (priv->conn)
    {
        while (count-- > 0)
        {
            int16_t res =
                std::sin(phase) * std::numeric_limits<int16_t>::max();

            for (chn = 0; chn < channels; chn++)
            {
                *((int16_t *)samples[chn]) = res;
                priv->buffer.write<default_endian>(res);
                samples[chn] += steps[chn];
            }

            phase += step;
            if (phase >= max_phase)
            {
                phase -= max_phase;
            }
        }
    }
    else
    {
        while (count-- > 0)
        {
            int16_t res =
                std::sin(phase) * std::numeric_limits<int16_t>::max();
            // put point in message to python

            for (chn = 0; chn < channels; chn++)
            {
                *((int16_t *)samples[chn]) = res;
                samples[chn] += steps[chn];
            }

            phase += step;
            if (phase >= max_phase)
            {
                phase -= max_phase;
            }
        }
    }
    priv->phase = phase;
}

static int xrun_recovery(snd_pcm_t *handle, int err)
{
    switch (err)
    {
    case -EPIPE:
        err = snd_pcm_prepare(handle);
        SndErr(err);
        break;

    case -ESTRPIPE:
        while ((err = snd_pcm_resume(handle)) == -EAGAIN)
            sleep(1); /* wait until the suspend flag is released */

        if (err < 0)
        {
            err = snd_pcm_prepare(handle);
            SndErr(err);
        }
        break;

    default:
        break;
    }

    return 0;
}

inline int handle_pcm(snd_pcm_t *handle, struct async_private_data *priv)
{
    const snd_pcm_channel_area_t *my_areas;
    snd_pcm_sframes_t commitres, avail, delayp;
    snd_pcm_uframes_t offset, frames;

    auto err = snd_pcm_avail_delay(handle, &avail, &delayp);
    SndErr(err);

    frames = avail;

    err = snd_pcm_mmap_begin(handle, &my_areas, &offset, &frames);
    SndErr(err);

    if (priv->conn)
    {
        err = snd_pcm_status(handle, priv->status);
        SndErr(err);

        snd_htimestamp_t tstamp;
        snd_pcm_status_get_htstamp(priv->status, &tstamp);

        /*
        CORAL_LOGGER.log("%lu %ld.%09ld\n", delayp, (long)tstamp.tv_sec,
                         tstamp.tv_nsec);
                         */

        {
            /* Start message-tracking context. */
            auto ctx = priv->buffer.context();

            /* Add custom message header. */
            priv->buffer.write<default_endian, struct_id_t>(0);

            /* Timestamp header. */
            priv->buffer.write<default_endian>(tstamp.tv_sec);
            priv->buffer.write<default_endian, uint32_t>(tstamp.tv_nsec);
            priv->buffer.write<default_endian, uint32_t>(delayp);

            // int16_t[] l/r samples...
            generate_sine_int16<>(my_areas, priv, offset, frames);
        }

        /* Send message. */
        std::size_t len = 0;
        LogReturnValIfNot(
            ToBool(priv->buffer.get_message(priv->flat.data(), len)), -1);
        priv->conn->send_message(priv->flat.data(), len);
    }
    else
    {
        generate_sine_int16<>(my_areas, priv, offset, frames);
    }

    commitres = snd_pcm_mmap_commit(handle, offset, frames);
    if (commitres < 0 or (snd_pcm_uframes_t) commitres != frames)
    {
        err = xrun_recovery(handle, commitres >= 0 ? -EPIPE : commitres);
        SndErr(err);
    }

    return 0;
}

static void async_direct_callback(snd_async_handler_t *ahandler)
{
    snd_pcm_t *handle = snd_async_handler_get_pcm(ahandler);
    struct async_private_data *data =
        (struct async_private_data *)snd_async_handler_get_callback_private(
            ahandler);
    int err;

    auto state = snd_pcm_state(handle);
    bool restart = false;
    switch (state)
    {
    case SND_PCM_STATE_PREPARED:
        CORAL_LOGGER.log("prepared (%d)\n", state);
        LogReturnIf(handle_pcm(handle, data));
        err = snd_pcm_start(handle);
        SndErrRet(err);
        break;

    case SND_PCM_STATE_RUNNING:
        break;

    case SND_PCM_STATE_XRUN:
        err = xrun_recovery(handle, -EPIPE);
        SndExit(err);
        restart = true;
        break;

    case SND_PCM_STATE_SUSPENDED:
        CORAL_LOGGER.log("suspend (%d)\n", state);
        err = xrun_recovery(handle, -ESTRPIPE);
        SndExit(err);
        break;

    default:
        CORAL_LOGGER.log("%d\n", state);
        break;
    }

    LogExitIf(handle_pcm(handle, data), 0);

    if (restart)
    {
        err = snd_pcm_start(handle);
        SndErrRet(err);
    }
}

template <ifgen_struct T>
inline void forward_struct(const T *elem, PcmEpollDgram &conn)
{
    Coral::MessageBuffer<T::size + sizeof(struct_id_t)> buffer;
    {
        auto ctx = buffer.context();
        ctx.template point<default_endian>(elem);
    }

    std::size_t len = 0;
    byte_array<T::size + sizeof(struct_id_t)> flat;
    LogReturnIfNot(ToBool(buffer.get_message(flat.data(), len)));
    conn.send_message(flat.data(), len);
}

void pcm_entry(Coral::CommandLine &cli)
{
    /* Initialize application. */
    WigwamApp app;
    app.setup_signal_handling();

    snd_pcm_t *handle;
    // move to command-line argument
    auto err = snd_pcm_open(&handle, "hw:2,0", SND_PCM_STREAM_PLAYBACK, 0);
    SndErrRet(err);

    struct async_private_data data;
    snd_pcm_sframes_t buffer_size;
    snd_pcm_sframes_t period_size;
    err = Wigwam::set_hwparams<>(handle, period_size, buffer_size);
    SndErrRet(err);

    err = Wigwam::set_swparams(handle, period_size, buffer_size);
    SndErrRet(err);

    snd_async_handler_t *ahandler;
    err = snd_async_add_pcm_handler(&ahandler, handle, async_direct_callback,
                                    &data);
    SndErrRet(err);

    snd_pcm_status_malloc(&data.status);

    /* Message interface. */
    StructReceiver receiver;
    data.pcm_control = &receiver.pcm_control;
    data.pcm_control->frequency = 440.0;

    receiver.non_struct = [](const std::byte *data, std::size_t len) {
        std::cout << "custom message: '";
        for (std::size_t i = 0; i < len; i++)
        {
            std::cout << char(data[i]);
        }
        std::cout << '\'' << std::endl;

        sigset_t mask, old_mask;
        sigemptyset(&mask);
        sigaddset(&mask, SIGIO);
        LogErrnoIf(sigprocmask(SIG_BLOCK, &mask, &old_mask) < 0);

        sleep(1);

        LogErrnoIf(sigprocmask(SIG_SETMASK, &old_mask, nullptr) < 0);

        return len;
    };

    const char *rx_name = cli.at<0>();
    const char *tx_name = cli.at<1>();
    if (rx_name and tx_name)
    {
        CORAL_LOGGER.flush = true;

        PcmEpollDgram conn(app.epoll, rx_name, tx_name);
        conn.callback = [&receiver](const std::byte *data, std::size_t len) {
            receiver.handle_message<>(data, len);
        };

        data.conn = &conn;

        /* Forward control messages (loopback). */
        receiver.pcm_control_handler =
            [&conn](const decltype(receiver.pcm_control) &instance) {
                forward_struct(&instance, conn);
            };

        LogReturnIf(handle_pcm(handle, &data));
        err = snd_pcm_start(handle);
        SndErrRet(err);
        app.run();
    }
    else
    {
        snd_output_t *output = NULL;
        err = snd_output_stdio_attach(&output, stdout, 0);
        SndErrRet(err);
        snd_pcm_dump(handle, output);

        LogReturnIf(handle_pcm(handle, &data));
        err = snd_pcm_start(handle);
        SndErrRet(err);
        app.run();
    }

    snd_pcm_status_free(data.status);
    snd_pcm_close(handle);
}

void register_pcm_commands(Coral::CommandLineApp &app)
{
    app.add_handler("pcm", pcm_entry, "[<rx name> <tx name>]");
}

} // namespace Wigwam
