#pragma once

/* third-party */
#include "coral/buffer/FullDuplexBuffer.h"
#include "coral/io/file_descriptors.h"

#include "EpollMixin.h"

namespace Wigwam
{

template <size_t tx_depth, size_t rx_depth, typename element_t = std::byte>
class EpollBuffer : public EpollMixin,
                    public Coral::FullDuplexBuffer<
                        EpollBuffer<tx_depth, rx_depth, element_t>, tx_depth,
                        rx_depth, element_t>
{
  public:
    using InputCallback =
        std::function<void(Coral::PcBuffer<rx_depth, element_t> *)>;

    EpollBuffer(int _fd, Epoll &_epoll, InputCallback _callback)
        : EpollMixin(_epoll), fd(_fd), callback(_callback)
    {
        /* Configure file descriptor. */
        assert(Coral::fd_set_blocking_state(fd));

        assert(epoll.event_handler(fd, [this](int fd, uint32_t events) {
            if (events & EPOLLIN)
            {
                handle_rx(fd);
            }
            if (events & EPOLLOUT)
            {
                handle_tx(fd);
            }
            return true;
        }));
        assert(epoll_add(fd));
    }

    void service_tx_impl(Coral::PcBuffer<tx_depth, element_t> *buf)
    {
        (void)buf;
        if (not sending)
        {
            assert(mod_sending(fd, true));
        }
    }

    void service_rx_impl(Coral::PcBuffer<rx_depth, element_t> *buf)
    {
        (void)buf;
        if (not receiving)
        {
            assert(mod_receiving(fd, true));
        }
    }

    inline bool puts(const char *message)
    {
        std::size_t len = strlen(message);
        return this->tx.try_push_n((const uint8_t *)message, len) == len;
    }

    inline bool puts(const std::string message)
    {
        return puts(message.data());
    }

  protected:
    int fd;
    InputCallback callback;

    inline void handle_rx(int _fd)
    {
        char data = '\0';

        /* Guard against runtime issues due to lack of reading end on rx
         * buffer. */
        if (this->rx.full())
        {
            assert(mod_receiving(_fd, false));
        }

        while (not this->rx.full() and read(_fd, &data, 1) == 1)
        {
            this->rx.push(data);
        }

        callback(&this->rx);
    }

    inline void handle_tx(int _fd)
    {
        uint8_t data;
        bool keep_going = true;

        while (not this->tx.empty() and keep_going)
        {
            data = this->tx.peek();
            keep_going = write(_fd, &data, 1) == 1;
            if (keep_going)
            {
                this->tx.pop(data);
            }
        }

        if (this->tx.empty())
        {
            assert(mod_sending(_fd, false));
        }
    }
};

} // namespace Wigwam
