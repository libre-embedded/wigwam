#include "WigwamApp.h"

namespace Wigwam
{

static bool signal_handler(int fd, uint32_t events)
{
    assert(events & EPOLLIN);

    signalfd_siginfo signal;
    while (read(fd, &signal, sizeof(signalfd_siginfo)) ==
           sizeof(signalfd_siginfo))
    {
        std::cout << "READ SIGNAL INFO" << std::endl;
    }

    std::cout << "received signal" << std::endl;

    return true;
}

void WigwamApp::setup_signal_handling(void)
{
    sigset_t mask;
    sigemptyset(&mask);

    /* Signals to handle. */
    sigaddset(&mask, SIGTERM);
    sigaddset(&mask, SIGINT);

    int result = sigprocmask(SIG_BLOCK, &mask, 0);
    if (result == -1)
    {
        perror(__FILE__);
    }

    int signal_fd = signalfd(-1, &mask, SFD_NONBLOCK);
    if (signal_fd == -1)
    {
        perror(__FILE__);
    }
    fds.add_fd("signalfd", signal_fd);

    assert(epoll.add(signal_fd, EPOLLIN));
    assert(epoll.event_handler(signal_fd, [this](int fd, uint32_t events) {
        running = false;
        return signal_handler(fd, events);
    }));
}

void WigwamApp::setup_stdio_terminal(void)
{
    int fd = fileno(stdin);
    if (not isatty(fd))
    {
        return;
    }

    /* Configure terminal. */
    term = new Coral::Termios(fd);
    assert(Coral::fd_set_blocking_state(fd));
    assert(term->set_echo(false));
    assert(term->set_canonical(false));

    /* Set up input handling. */
    assert(epoll.event_handler(fd, [this](int fd, uint32_t events) {
        (void)this;
        (void)fd;

        if (events & EPOLLIN)
        {
            char data = '\0';
            while (read(fd, &data, 1) == 1)
            {
                /* shouldn't directly write to stdout */
                std::cout << int(data);
                if (iscntrl(data))
                {
                    std::cout << " <cntrl>";
                }
                else
                {
                    std::cout << " (" << data << ")";
                }
                std::cout << std::endl;
            }
        }

        return true;
    }));
    assert(epoll.add(fd, EPOLLIN));
}

} // namespace Wigwam
