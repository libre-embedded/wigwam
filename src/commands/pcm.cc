#include "io/pcm.h"
#include "WigwamApp.h"
#include "generated/custom/struct_receiver.h"
#include "io/net/EpollDgram.h"
#include "pcm.h"
#include <cmath>

namespace Wigwam
{

template <auto sample_rate = SampleRate_default> struct Phase
{
    double value = 0.0;

    static constexpr auto max_phase = std::numbers::pi * 2;
    static constexpr auto step_rad =
        max_phase / std::to_underlying(sample_rate);

    inline void step(void)
    {
        value += step_rad;
        if (value >= max_phase)
        {
            value -= max_phase;
        }
    }
};

struct TrigWaveform
{
    // make a reference?
    Phase<> phase;

    template <std::integral raw_sample_t>
    inline raw_sample_t integral_sin(double frequency, bool do_step = true)
    {
        auto result = std::sin(frequency * phase.value) *
                      std::numeric_limits<raw_sample_t>::max();
        if (do_step)
        {
            phase.step();
        }
        return result;
    }
};

template <std::size_t mtu = 8192, std::size_t max_messages = 4>
struct RuntimeStateBase
{
    // decouple
    TrigWaveform trig;
    PcmControl *pcm_control;

    /* Unix socket messaging. */
    Coral::MessageBuffer<mtu> buffer;
    byte_array<mtu> flat;
    using Dgram = EpollDgram<mtu, max_messages>;
    Dgram *conn = nullptr;

    /* PCM state. */
    snd_pcm_status_t *status;

    struct sample_writer
    {
        uint8_t *head;
        int stride;
    };
    template <class T> using audio_array = std::array<T, Audio::sample_length>;
    audio_array<sample_writer> writers;

    inline void initialize(const snd_pcm_channel_area_t *areas,
                           snd_pcm_uframes_t offset)
    {
        for (auto chn = 0u; chn < writers.size(); chn++)
        {
            auto modulo = areas[chn].first % 8;
            LogExitIf(modulo, EXIT_FAILURE);

            writers[chn].head =
                (((unsigned char *)areas[chn].addr) + (areas[chn].first / 8));

            modulo = areas[chn].step % 16;
            LogExitIf(modulo, EXIT_FAILURE);

            writers[chn].stride = areas[chn].step / 8;
            writers[chn].head += offset * writers[chn].stride;
        }
    }

    template <std::integral raw_sample_t>
    inline void write_sample(audio_array<raw_sample_t> &samples)
    {
        for (auto chn = 0u; chn < samples.size(); chn++)
        {
            *((raw_sample_t *)writers[chn].head) = samples[chn];
            writers[chn].head += writers[chn].stride;

            if (conn)
            {
                buffer.template write<default_endian>(samples[chn]);
            }
        }
    }
};
using RuntimeState = RuntimeStateBase<>;

template <std::integral raw_sample_t = int16_t>
static inline void handle_samples(const snd_pcm_channel_area_t *areas,
                                  RuntimeState *state,
                                  snd_pcm_uframes_t offset, int count)
{
    state->initialize(areas, offset);

    RuntimeState::audio_array<raw_sample_t> scratch;

    while (count-- > 0)
    {
        /* Populate channel samples. */
        auto res = state->trig.integral_sin<raw_sample_t>(
            state->pcm_control->frequency);
        for (auto chn = 0u; chn < scratch.size(); chn++)
        {
            scratch[chn] = res;
        }

        state->write_sample<raw_sample_t>(scratch);
    }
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

inline int handle_pcm(snd_pcm_t *handle, RuntimeState *state,
                      bool start = false)
{
    const snd_pcm_channel_area_t *my_areas;
    snd_pcm_sframes_t commitres, avail, delayp;
    snd_pcm_uframes_t offset, frames;

    auto err = snd_pcm_avail_delay(handle, &avail, &delayp);
    SndErr(err);

    frames = avail;

    err = snd_pcm_mmap_begin(handle, &my_areas, &offset, &frames);
    SndErr(err);

    if (state->conn)
    {
        err = snd_pcm_status(handle, state->status);
        SndErr(err);

        snd_htimestamp_t tstamp;
        snd_pcm_status_get_htstamp(state->status, &tstamp);
        {
            /* Start message-tracking context. */
            auto ctx = state->buffer.context();

            /* Add custom message header. */
            state->buffer.write<default_endian, struct_id_t>(0);

            /* Timestamp header. */
            state->buffer.write<default_endian>(tstamp.tv_sec);
            state->buffer.write<default_endian, uint32_t>(tstamp.tv_nsec);
            state->buffer.write<default_endian, uint32_t>(delayp);

            handle_samples<>(my_areas, state, offset, frames);
        }

        /* Send message. */
        std::size_t len = 0;
        LogReturnValIfNot(
            ToBool(state->buffer.get_message(state->flat.data(), len)), -1);
        state->conn->send_message(state->flat.data(), len);
    }
    else
    {
        handle_samples<>(my_areas, state, offset, frames);
    }

    commitres = snd_pcm_mmap_commit(handle, offset, frames);
    if (commitres < 0 or (snd_pcm_uframes_t) commitres != frames)
    {
        err = xrun_recovery(handle, commitres >= 0 ? -EPIPE : commitres);
        SndErr(err);
    }

    if (start)
    {
        err = snd_pcm_start(handle);
        SndErr(err);
    }

    return 0;
}

#ifndef ESTRPIPE
#define ESTRPIPE ESPIPE
#endif

static inline bool handle_pcm_state(snd_pcm_t *handle)
{
    auto state = snd_pcm_state(handle);
    bool start = false;
    int err;

    switch (state)
    {
    case SND_PCM_STATE_PREPARED:
        CORAL_LOGGER.log("PREPARED\n");
        start = true;
        break;

    case SND_PCM_STATE_RUNNING:
        break;

    case SND_PCM_STATE_XRUN:
        err = xrun_recovery(handle, -EPIPE);
        SndExit(err);
        start = true;
        break;

    case SND_PCM_STATE_SUSPENDED:
        CORAL_LOGGER.log("SUSPENDED\n");
        err = xrun_recovery(handle, -ESTRPIPE);
        SndExit(err);
        break;

    default:
        CORAL_LOGGER.log("%d\n", state);
        break;
    }

    return start;
}

static void async_direct_callback(snd_async_handler_t *ahandler)
{
    snd_pcm_t *handle = snd_async_handler_get_pcm(ahandler);
    RuntimeState *data =
        (RuntimeState *)snd_async_handler_get_callback_private(ahandler);

    int tries = 3;
    int err = -EPIPE;
    while (err == -EPIPE and tries--)
    {
        err = handle_pcm(handle, data, handle_pcm_state(handle));
    }
    SndExit(err);
}

void pcm_entry(Coral::CommandLine &cli)
{
    /* Initialize application. */
    WigwamApp app;
    app.setup_signal_handling();

    snd_pcm_t *handle;
    auto err = snd_pcm_open(&handle, cli.at<0>(), SND_PCM_STREAM_PLAYBACK, 0);
    SndErrRet(err);

    RuntimeState data;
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

    const char *rx_name = cli.at<1>();
    const char *tx_name = cli.at<2>();
    if (rx_name and tx_name)
    {
        CORAL_LOGGER.flush = true;

        RuntimeState::Dgram conn(app.epoll, rx_name, tx_name);
        conn.callback = [&receiver](const std::byte *data, std::size_t len) {
            receiver.handle_message<>(data, len);
        };

        data.conn = &conn;

        /* Forward control messages (loopback). */
        receiver.pcm_control_handler =
            [&conn](const decltype(receiver.pcm_control) &instance) {
                conn.forward(&instance);
            };

        /* Send initial state feedback. */
        conn.forward(&receiver.pcm_control);

        LogReturnIf(handle_pcm(handle, &data, true));
        app.run();
    }
    else
    {
        snd_output_t *output = NULL;
        err = snd_output_stdio_attach(&output, stdout, 0);
        SndErrRet(err);
        snd_pcm_dump(handle, output);

        LogReturnIf(handle_pcm(handle, &data, true));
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
