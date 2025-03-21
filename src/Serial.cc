#include "Serial.h"

namespace Wigwam
{

Serial::Serial(int fd, Epoll &_epoll)
    : term(fd, false /* auto close */), echo(false), encoder(), decoder(),
      epoll(_epoll), sending(false), can_stage(true), encoding(false)
{
    /* Configure file descriptor. */
    assert(Coral::fd_set_blocking_state(term.fd));

    /* Configure terminal. */
    assert(term.set_echo(false));
    assert(term.set_canonical(false));

    /* Register I/O handler. */
    assert(epoll.event_handler(term.fd, [this](int fd, uint32_t events) {
        /* Handle input. */
        if (events & EPOLLIN)
        {
            char data = '\0';
            while (read(fd, &data, 1) == 1)
            {
                rx.push(data, true /* drop */);

                // should delete this as it bypasses cobs
                if (echo)
                {
                    tx.push(data, true /* drop */);
                }
            }
        }

        /* Handle output. */
        if (events & EPOLLOUT)
        {
            /* Only handle one transmit iteration. */
            uint8_t data;
            assert(tx.pop(data));
            assert(write(fd, &data, 1) == 1);
            poll_encode();
            check_tx_empty(fd);
        }

        return true;
    }));
    assert(epoll.add(term.fd, EPOLLIN));
}

void Serial::set_message_callback(Decoder::MessageCallback callback)
{
    decoder.set_message_callback(callback);
}

void Serial::check_tx_empty(int fd)
{
    if (tx.empty())
    {
        assert(epoll.mod(fd, EPOLLIN));
        sending = false;
    }
}

bool Serial::stage(const uint8_t *_data, std::size_t _length)
{
    bool result = false;

    if (can_stage)
    {
        result = encoder.stage(_data, _length);
        if (result)
        {
            can_stage = false;
            encoding = true;
            poll_encode();
        }
    }

    return result;
}

void Serial::poll_encode(void)
{
    if (encoding)
    {
        if (encoder.encode(tx))
        {
            encoding = false;

            // callback interface for this?
            can_stage = true;
        }
    }
}

bool Serial::set_baud(long baud)
{
    speed_t speed;

    /* Could be upgraded to handle setting a non-standard baud rate. */
    bool result = Coral::baud_to_speed(baud, speed);

    if (result)
    {
        result = cfsetspeed(&term.current, speed) == 0;
        assert(term.setattrs());
    }

    return result;
}

void Serial::service_tx_impl(TxBuffer *buf)
{
    (void)buf;

    /* Ensure epoll is configured to drain this buffer. */
    if (not sending)
    {
        sending = true;
        assert(epoll.mod(term.fd, EPOLLIN | EPOLLOUT));
    }
}

void Serial::service_rx_impl(RxBuffer *buf)
{
    /* Decode messages (which will trigger decoder's register callback). */
    decoder.dispatch(*buf);
}

} // namespace Wigwam
