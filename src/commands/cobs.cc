/* third-party */
#include "coral/buffer/PcBuffer.h"
#include "coral/cli/Termios.h"
#include "coral/cli/termios_util.h"

/* internal */
#include "WigwamApp.h"
#include "app.h"
#include "cobs.h"

namespace Wigwam
{

static void configure_port(Coral::Termios &term, long baud)
{
    /* Configure file descriptor. */
    assert(Coral::fd_set_blocking_state(term.fd));
    Coral::fd_info(term.fd);

    /* Could be upgraded to handle setting a non-standard baud rate. */
    speed_t speed;
    assert(Coral::baud_to_speed(baud, speed));
    assert(cfsetspeed(&term.current, speed) == 0);

    /* Configure terminal. */
    assert(term.set_echo(false));
    assert(term.set_canonical(false));
    assert(term.setattrs());
    term.info();
}

void cobs_entry(Coral::CommandLine &cli)
{
    /* Initialize application. */
    WigwamApp app;
    app.setup_signal_handling();

    // arg 0 - string (file path)
    const char *path = cli.at<0>(&app.log);
    assert(app.fds.add_file_fd(path));
    Coral::Termios term =
        Coral::Termios(app.fds[path], false /* auto close */);

    // arg 1 - baud rate
    long baud;
    assert(cli.as_long<1>(baud, &app.log));

    configure_port(term, baud);

    Coral::PcBuffer<256, char> output_buffer;

    assert(app.epoll.event_handler(
        term.fd, [&output_buffer, &app](int fd, uint32_t events) {
            /* Handle input. */
            if (events & EPOLLIN)
            {
                char data = '\0';
                while (read(fd, &data, 1) > 0)
                {
                    assert(output_buffer.push(data));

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

            /* Handle output. */
            if (events & EPOLLOUT)
            {
                char data;
                assert(output_buffer.pop(data));
                assert(write(fd, &data, 1));

                if (output_buffer.empty())
                {
                    assert(app.epoll.mod(fd, EPOLLIN));
                }
            }
            else if (not output_buffer.empty())
            {
                assert(app.epoll.mod(fd, events | EPOLLOUT));
            }

            return true;
        }));
    app.epoll.add(term.fd, EPOLLIN);

    // demo receiving characters (epoll?)

    // arg 2 - uint16 (udp rx)
    // start listening for messages

    // arg 3 - uint16
    // arg 4 - string (default '127.0.0.1')
    // what are the DNS interfaces?

    /* Run application. */
    while (app.epoll.has_handlers() and app.running)
    {
        app.epoll.run();
    }
}

void register_cobs_commands(Coral::CommandLineApp &app)
{
    app.add_handler("cobs", cobs_entry,
                    "<device path> <baud rate> <rx port> <tx port> [<tx host> "
                    "(default: '127.0.0.1')]");
}

}; // namespace Wigwam
