/* third-party */
#include "coral/io/file_descriptors.h"

/* internal */
#include "Terminal.h"

/* toolchain */
#include <sstream>

namespace Wigwam
{

Terminal::Terminal(int _fd, Epoll &_epoll, InputCallback _callback)
    : EpollMixin(_epoll), quit(false), term(_fd, false /* auto close */),
      callback(_callback)
{
    /* Configure file descriptor. */
    assert(Coral::fd_set_blocking_state(term.fd));

    /* Configure terminal. */
    assert(term.set_echo(false));
    assert(term.set_canonical(false));

    assert(epoll.event_handler(term.fd, [this](int fd, uint32_t events) {
        if (events & EPOLLIN)
        {
            char data = '\0';
            while (not rx.full() and read(fd, &data, 1) == 1)
            {
                rx.push(data);
            }
            callback(&rx);
        }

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
                }
            }
            check_tx_empty(fd);
        }

        return true;
    }));
    assert(epoll_add(term.fd));

    /* Save state. */
    assert(esc_seq(7));
}

Terminal::~Terminal()
{
    /* Restore state. */
    assert(esc_seq(8));
}

void Terminal::service_tx_impl(TxBuffer *buf)
{
    (void)buf;

    /* Ensure epoll is configured to drain this buffer. */
    if (not sending)
    {
        assert(mod_sending(term.fd, true));
    }
}

void Terminal::service_rx_impl(RxBuffer *buf)
{
    (void)buf;
    if (not receiving)
    {
        assert(mod_receiving(term.fd, true));
    }
}

} // namespace Wigwam
