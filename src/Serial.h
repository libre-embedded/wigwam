#pragma once

/* third-party */
#include "coral/buffer/FullDuplexBuffer.h"
#include "coral/buffer/cobs/Decoder.h"
#include "coral/buffer/cobs/Encoder.h"
#include "coral/cli/Termios.h"
#include "coral/cli/termios_util.h"
#include "coral/io/file_descriptors.h"

/* internal */
#include "EpollMixin.h"

namespace Wigwam
{

static constexpr size_t serial_mtu = 8192;

class Serial
    : public Coral::FullDuplexBuffer<Serial, serial_mtu, serial_mtu, uint8_t>,
      public EpollMixin
{
  public:
    using Encoder = Coral::Cobs::MessageEncoder;
    using Decoder = Coral::Cobs::MessageDecoder<serial_mtu>;

    Serial(int fd, Epoll &_epoll);

    /* Configuring. */
    bool set_baud(long baud);

    /* Messaging. */
    void set_message_callback(Decoder::MessageCallback callback);

    bool stage(const uint8_t *_data, std::size_t _length);
    inline bool stage(const char *message)
    {
        return stage((const uint8_t *)message, strlen(message));
    }
    inline bool stage(const std::string message)
    {
        return stage(message.data());
    }

    // add an interface for "can stage next message" (should this be passed
    // with 'stage' ?) callback
    inline bool tx_ready()
    {
        return can_stage;
    }

    void service_tx_impl(TxBuffer *buf);
    void service_rx_impl(RxBuffer *buf);

    Coral::Termios term;

  protected:
    Encoder encoder;
    Decoder decoder;
    bool can_stage;

    inline void check_tx_empty(int _fd)
    {
        if (tx.empty() and sending)
        {
            assert(mod_sending(_fd, false));
        }
    }

    inline void poll_encode(void)
    {
        if (not can_stage and encoder.encode(tx))
        {
            // callback?
            can_stage = true;
        }
    }
};

} // namespace Wigwam
