/* third-party */
#include "coral/logging/macros.h"

/* internal */
#include "Serial.h"

namespace Wigwam
{

Serial::Serial(int fd, Epoll &_epoll)
    : EpollBuffer<serial_mtu, serial_mtu, uint8_t>(
          fd, _epoll, [this](RxBuffer *buf) { decoder.dispatch(*buf); }),
      term(fd, false /* auto close */), encoder(), decoder(), can_stage(true)
{
    /* Configure terminal. */
    LogErrnoIfNot(term.set_echo(false));
    LogErrnoIfNot(term.set_canonical(false));

    /* Advance encoding process whenever space appears in transmit buffer. */
    tx.set_space_available([this](TxBuffer *buf) {
        (void)buf;
        poll_encode();
    });
}

void Serial::set_message_callback(Decoder::MessageCallback callback)
{
    decoder.set_message_callback(callback);
}

Coral::Result Serial::stage(const uint8_t *_data, std::size_t _length)
{
    auto result = FAIL;

    if (can_stage)
    {
        result = encoder.stage(_data, _length);
        if (ToBool(result))
        {
            can_stage = false;
            poll_encode();
        }
    }

    return result;
}

} // namespace Wigwam
