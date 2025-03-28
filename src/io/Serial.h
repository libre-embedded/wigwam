#pragma once

/* toolchain */
#include <cassert>

/* third-party */
#include "coral/buffer/cobs/Decoder.h"
#include "coral/buffer/cobs/Encoder.h"
#include "coral/cli/Termios.h"
#include "coral/cli/termios_util.h"

/* internal */
#include "EpollBuffer.h"

namespace Wigwam
{

static constexpr size_t serial_mtu = 8192;

class Serial : public EpollBuffer<serial_mtu, serial_mtu, uint8_t>
{
  public:
    using Encoder = Coral::Cobs::MessageEncoder;
    using Decoder = Coral::Cobs::MessageDecoder<serial_mtu>;

    Serial(int fd, Epoll &_epoll);

    /* Messaging. */
    void set_message_callback(Decoder::MessageCallback callback);

    Coral::Result stage(const uint8_t *_data, std::size_t _length);
    inline Coral::Result stage(const char *message)
    {
        return stage((const uint8_t *)message, strlen(message));
    }
    inline Coral::Result stage(const std::string message)
    {
        return stage(message.data());
    }

    // add an interface for "can stage next message" (should this be passed
    // with 'stage' ?) callback
    inline bool tx_ready()
    {
        return can_stage;
    }

    Coral::Termios term;

  protected:
    Encoder encoder;
    Decoder decoder;
    bool can_stage;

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
