#pragma once

/* third-party */
#include "coral/buffer/FullDuplexBuffer.h"
#include "coral/io/file_descriptors.h"
#include "coral/logging/macros.h"

/* internal */
#include "EpollMixin.h"
#include "generated/ifgen/common.h"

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
        : EpollMixin(_epoll), fd(_fd), callback(_callback), tx_posix(),
          tx_posix_count()
    {
        /* Configure file descriptor. */
        LogErrnoIfNot(Coral::fd_set_blocking_state(fd));

        LogErrnoIfNot(epoll.event_handler(fd, [this](int fd, uint32_t events) {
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
        LogErrnoIfNot(epoll_add(fd));
    }

    void service_tx_impl(Coral::PcBuffer<tx_depth, element_t> *buf)
    {
        (void)buf;
        if (not sending)
        {
            mod_sending(fd, true);
        }
    }

    void service_rx_impl(Coral::PcBuffer<rx_depth, element_t> *buf)
    {
        (void)buf;
        if (not receiving)
        {
            mod_receiving(fd, true);
        }
    }

    inline Coral::Result puts(const char *message)
    {
        return this->tx.push_n((const element_t *)message, strlen(message));
    }

    inline Coral::Result puts(const std::string message)
    {
        return puts(message.data());
    }

  protected:
    int fd;
    InputCallback callback;
    std::array<uint8_t, tx_depth> tx_posix;
    std::size_t tx_posix_count;

    inline void handle_rx(int _fd)
    {
        char data = '\0';

        /* Guard against runtime issues due to lack of reading end on rx
         * buffer. */
        if (this->rx.full())
        {
            mod_receiving(_fd, false);
        }

        while (not this->rx.full() and read(_fd, &data, 1) == 1)
        {
            this->rx.push(data);
        }

        callback(&this->rx);
    }

    inline void handle_tx(int _fd)
    {
        // element_t data;
        bool keep_going = true;

        while (not this->tx.empty() and keep_going)
        {
            /*
            data = this->tx.peek();
            keep_going = write(_fd, &data, 1) == 1;
            if (keep_going)
            {
                this->tx.pop(data);
            }
            */

            if (!tx_posix_count)
            {
                tx_posix_count = this->tx.template try_pop_n<>(tx_posix);
            }

            auto actual = write(_fd, tx_posix.data(), tx_posix_count);
            keep_going = actual > 0;
            if (actual == -1)
            {
                // handle error
            }
            else
            {
                tx_posix_count -= actual;
            }
        }

        if (this->tx.empty())
        {
            mod_sending(_fd, false);
        }
    }
};

} // namespace Wigwam
