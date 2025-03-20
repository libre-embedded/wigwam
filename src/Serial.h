#pragma once

/* third-party */
#include "coral/buffer/FullDuplexBuffer.h"
#include "coral/buffer/cobs/Decoder.h"
#include "coral/buffer/cobs/Encoder.h"
#include "coral/cli/Termios.h"
#include "coral/cli/termios_util.h"
#include "coral/io/file_descriptors.h"

/* internal */
#include "EpollManager.h"

namespace Wigwam
{

static constexpr size_t serial_mtu = 8192;

class Serial
    : public Coral::FullDuplexBuffer<Serial, serial_mtu, serial_mtu, uint8_t>
{
  public:
    using Encoder = Coral::Cobs::MessageEncoder;
    using Decoder = Coral::Cobs::MessageDecoder<serial_mtu>;

    Serial(int fd, Epoll &_epoll);

    bool set_baud(long baud);
    void set_message_callback(Decoder::MessageCallback callback);

    /* Needs an interface for sending messages. */

    void service_tx_impl(TxBuffer *buf);
    void service_rx_impl(RxBuffer *buf);

    Coral::Termios term;
    bool echo;

  protected:
    Encoder encoder;
    Decoder decoder;
    Epoll &epoll;
    bool sending;

    void check_tx_empty(int fd);
};

} // namespace Wigwam
