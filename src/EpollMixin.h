#pragma once

/* internal */
#include "EpollManager.h"

namespace Wigwam
{

class EpollMixin
{
  public:
    EpollMixin(Epoll &_epoll) : epoll(_epoll), sending(false), receiving(true)
    {
    }

  protected:
    Epoll &epoll;
    bool sending;
    bool receiving;

    inline uint32_t epoll_events(void)
    {
        uint32_t result = 0;
        if (sending)
        {
            result |= EPOLLOUT;
        }
        if (receiving)
        {
            result |= EPOLLIN;
        }
        return result;
    }

    inline bool epoll_add(int fd)
    {
        return epoll.add(fd, epoll_events());
    }

    inline bool epoll_mod(int fd)
    {
        return epoll.mod(fd, epoll_events());
    }

    inline bool mod_sending(int fd, bool state)
    {
        bool result = true;

        if (sending != state)
        {
            sending = state;
            result = epoll_mod(fd);
        }

        return result;
    }

    inline bool mod_receiving(int fd, bool state)
    {
        bool result = true;

        if (receiving != state)
        {
            receiving = state;
            result = epoll_mod(fd);
        }

        return result;
    }
};

} // namespace Wigwam
