#pragma once

/* third-party */
#include "coral/buffer/MessageBuffer.h"

/* internal */
#include "../EpollMixin.h"

/* linux */
#include <sys/socket.h>
#include <sys/un.h>

namespace Wigwam
{

template <std::size_t mtu, std::size_t max_messages,
          typename element_t = std::byte>
class EpollDgram : public EpollMixin,
                   protected Coral::MessageBuffer<mtu * max_messages,
                                                  max_messages, element_t>
{
  public:
    using MessageCallback =
        std::function<void(const element_t *, std::size_t)>;

    EpollDgram(Epoll &_epoll, const char *rx_name, const char *tx_name)
        : EpollMixin(_epoll),
          Coral::MessageBuffer<mtu * max_messages, max_messages>(),
          callback(nullptr)
    {
        /* Create socket. */
        fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_NONBLOCK, 0);
        LogErrnoIf(fd == -1);

        memset(&addr, 0, sizeof(struct sockaddr_un));
        addr.sun_family = AF_UNIX;

        /* Set receive address and bind. */
        auto len = strlen(rx_name);
        LogReturnIfNot(len);
        memcpy(&addr.sun_path[1], rx_name, len);
        LogErrnoIf(bind(fd, (const sockaddr *)&addr,
                        offsetof(struct sockaddr_un, sun_path) + 1 + len) ==
                   -1);

        /* Set send address and connect. */
        len = strlen(tx_name);
        LogReturnIfNot(len);
        memcpy(&addr.sun_path[1], tx_name, len);
        LogErrnoIf(connect(fd, (const sockaddr *)&addr,
                           offsetof(struct sockaddr_un, sun_path) + 1 + len) ==
                   -1);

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

    /* Handles poking epoll. */
    inline Coral::Result send_message(const element_t *data, std::size_t len)
    {
        auto result = this->put_message(data, len);
        if (ToBool(result))
        {
            mod_sending(fd, true);
        }
        return result;
    }

    template <ifgen_struct T> inline Coral::Result forward(const T *elem)
    {
        Coral::MessageBuffer<T::size + sizeof(struct_id_t)> buffer;
        {
            auto ctx = buffer.context();
            ctx.template point<default_endian>(elem);
        }

        std::size_t len = 0;
        byte_array<T::size + sizeof(struct_id_t)> flat;
        LogFailIfNot(ToBool(buffer.get_message(flat.data(), len)));
        return send_message(flat.data(), len);
    }

    MessageCallback callback;

  protected:
    int fd;
    struct sockaddr_un addr;
    element_t scratch[mtu];

    inline void handle_rx(int _fd)
    {
        ssize_t result = read(_fd, scratch, mtu);
        if (result == -1)
        {
            LogErrno;
        }
        else if (callback)
        {
            callback(scratch, result);
        }
    }

    inline void handle_tx(int _fd)
    {
        std::size_t len = 0;

        if (ToBool(this->get_message(scratch, len)))
        {
            LogErrnoIf(write(_fd, scratch, len) == -1);
        }

        if (this->empty())
        {
            mod_sending(_fd, false);
        }
    }
};

} // namespace Wigwam
