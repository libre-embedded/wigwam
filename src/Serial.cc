#include "Serial.h"

namespace Wigwam
{

Serial::Serial(int fd, Epoll &_epoll)
    : EpollMixin(_epoll), term(fd, false /* auto close */), encoder(),
      decoder(), can_stage(true)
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
            while (not rx.full() and read(fd, &data, 1) == 1)
            {
                rx.push(data);
            }
            decoder.dispatch(rx);
        }

        /* Handle output. */
        if (events & EPOLLOUT)
        {
            uint8_t data;
            bool keep_going = true;
            while (not tx.empty() and keep_going)
            {
                data = tx.peek();
                keep_going = write(fd, &data, 1) == 1;
                if (keep_going)
                {
                    tx.pop(data);
                    poll_encode();
                }
            }
            check_tx_empty(fd);
        }

        return true;
    }));
    assert(epoll_add(term.fd));
}

void Serial::set_message_callback(Decoder::MessageCallback callback)
{
    decoder.set_message_callback(callback);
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
            poll_encode();
        }
    }

    return result;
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
    if (not sending)
    {
        assert(mod_sending(term.fd, true));
    }
}

void Serial::service_rx_impl(RxBuffer *buf)
{
    (void)buf;
    if (not receiving)
    {
        assert(mod_receiving(term.fd, true));
    }
}

} // namespace Wigwam
