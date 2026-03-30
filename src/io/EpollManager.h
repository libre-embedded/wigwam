/**
 * \file
 * \brief An interface for epoll.
 */
#pragma once

/* linux */
#include <signal.h>
#include <sys/epoll.h>

/* toolchain */
#include <array>
#include <functional>
#include <iostream>
#include <unistd.h>

/* third-party */
#include "coral/logging/macros.h"

/* internal */
#include "coral/cli/text.h"

namespace Wigwam
{

template <int max_events = 64> class EpollManager
{
  public:
    using EventCallback = std::function<bool(int, uint32_t)>;

    EpollManager() : epoll_fd(epoll_create1(0)), valid(), events(), handlers()
    {
        valid = epoll_fd != -1;
        LogErrnoIfNot(epoll_fd);

        sigemptyset(&new_mask);
        sigaddset(&new_mask, SIGIO);
        sigaddset(&new_mask, SIGINT);
    }

    ~EpollManager()
    {
        LogErrnoIfNot(close(epoll_fd) == 0);
    }

    bool event_handler(int fd, EventCallback callback)
    {
        bool result = not handlers.contains(fd);
        if (result)
        {
            handlers.emplace(fd, callback);
        }
        return result;
    }

    bool has_handlers(void)
    {
        return not handlers.empty();
    }

    Coral::Result add(int fd, uint32_t events)
    {
        return ctl(op_add, fd, events);
    }

    Coral::Result mod(int fd, uint32_t events)
    {
        return ctl(op_mod, fd, events);
    }

    Coral::Result del(int fd, uint32_t events)
    {
        return ctl(op_del, fd, events);
    }

    int run(int timeout = -1)
    {
        int result = wait(timeout);

        if (result == -1)
        {
            /* Signal handlers interrupting is expected. */
            if (errno != EINTR)
            {
                LogErrno;
            }
        }
        else
        {
            LogErrnoIf(sigprocmask(SIG_BLOCK, &new_mask, &old_mask) < 0);

            for (int i = 0; i < result; i++)
            {
                epoll_event &event = events[i];
                int fd = event.data.fd;

                if (handlers.contains(fd))
                {
                    if (!handlers[fd](fd, event.events))
                    {
                        handlers.erase(fd);
                    }
                }
            }

            LogErrnoIf(sigprocmask(SIG_SETMASK, &old_mask, nullptr) < 0);
        }

        return result;
    }

    int epoll_fd;

  protected:
    bool valid;
    std::array<epoll_event, max_events> events;
    std::map<int, EventCallback> handlers;
    sigset_t new_mask, old_mask;

    enum operation : int
    {
        op_add = EPOLL_CTL_ADD,
        op_mod = EPOLL_CTL_MOD,
        op_del = EPOLL_CTL_DEL,
    };

    Coral::Result ctl(operation op, int fd, uint32_t events)
    {
        bool result = false;
        if (valid)
        {
            struct epoll_event event = {.events = events, .data = {.fd = fd}};
            result = epoll_ctl(epoll_fd, op, fd, &event) == 0;
        }
        return ToResult(result);
    }

    int wait(int timeout)
    {
        return epoll_wait(epoll_fd, events.data(), max_events, timeout);
    }
};

using Epoll = EpollManager<>;

} // namespace Wigwam
