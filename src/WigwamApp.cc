/* third-party */
#include "coral/logging/macros.h"

/* internal */
#include "WigwamApp.h"

/* toolchain */
#include <sstream>

namespace Wigwam
{

static bool signal_handler(int fd, uint32_t events)
{
    (void)events;
    assert(events & EPOLLIN);

    signalfd_siginfo signal;
    while (read(fd, &signal, sizeof(signalfd_siginfo)) ==
           sizeof(signalfd_siginfo))
    {
        CORAL_LOGGER.log("Received signal: (%u) %s.\n", signal.ssi_signo,
                         strsignal(signal.ssi_signo));
    }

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
    LogErrnoIf(result == -1);

    int signal_fd = signalfd(-1, &mask, SFD_NONBLOCK);
    LogErrnoIf(signal_fd == -1);
    LogIfNot(fds.add_fd("signalfd", signal_fd));

    LogErrnoIfNot(
        epoll.event_handler(signal_fd, [this](int fd, uint32_t events) {
            running = false;
            return signal_handler(fd, events);
        }));

    LogErrnoIfNot(epoll.add(signal_fd, EPOLLIN));
}

void WigwamApp::setup_stdio_terminal(
    Coral::CommandLineApp::CommandRegistration register_commands)
{
    /* Set up command-line interface. */
    cli = new Coral::CommandLineApp(register_commands, cli_input, &log);

    /* Common commands. */
    cli->add_handler(
        "quit",
        [this](Coral::CommandLine &input) {
            (void)input;
            running = false;
            if (term)
            {
                term->quit = true;
            }
        },
        "shut down application");

    /* Set up terminal. */
    int fd = fileno(stdin);
    if (not isatty(fd))
    {
        return;
    }
    term = new Terminal(
        fd, epoll, [this](Terminal::RxBuffer *buf) { input_callback(buf); },
        true /* echo */, true /* canonical */);
}

void WigwamApp::input_callback(Terminal::RxBuffer *buf)
{
    uint8_t data = 0;

    std::ostringstream output;

    while (not buf->empty())
    {
        buf->pop(data);

        if (cli)
        {
            cli_input.push(data);
        }
        else
        {
            /*
            switch (data)
            {
            case 'q':
                term->quit = true;
                break;
            default:
                output << int(data);
                if (iscntrl(data))
                {
                    output << " <cntrl>";
                }
                else
                {
                    output << " (" << (char)data << ")";
                }
                output << std::endl;
            }
            */
        }
    }

    if (output.tellp() > 0)
    {
        term->puts(output.str());
    }
}

} // namespace Wigwam
