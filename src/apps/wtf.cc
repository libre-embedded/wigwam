/* third-party */
#include "coral/cli/Termios.h"
#include "coral/cli/termios_util.h"

/* internal */
#include "WigwamApp.h"

/* toolchain */
#include <fcntl.h>
#include <stdio.h>

namespace Wigwam
{

static void echo_input(int data)
{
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

static bool echo_handler(int fd, uint32_t events)
{
    bool result = events & EPOLLIN;

    /* Read from the file descriptor. */
    if (result)
    {
        char data = '\0';
        while (read(fd, &data, 1) == 1 && result)
        {
            echo_input(data);
        }
    }

    return result;
}

} // namespace Wigwam

int main(int argc, const char **argv)
{
    (void)argc;
    (void)argv;
    using namespace Wigwam;

    WigwamApp app;
    app.setup_signal_handling();

    int serial_port = open("/dev/ttyUSB0", O_RDWR);
    {
        Coral::Termios term = Coral::Termios(serial_port);
        assert(Coral::fd_set_blocking_state(term.fd));
        Coral::fd_info(term.fd);

        speed_t speed;
        assert(Coral::baud_to_speed(115200, speed));
        assert(cfsetspeed(&term.current, speed) == 0);
        assert(term.set_echo(false));
        assert(term.set_canonical(false));
        assert(term.setattrs());
        term.info();

        const char *message = "TEST MESSAGE\r\n";
        std::cout << write(serial_port, message, strlen(message)) << std::endl;

        assert(app.epoll.event_handler(term.fd, echo_handler));
        app.epoll.add(term.fd, EPOLLIN);

        while (app.epoll.has_handlers() and app.running)
        {
            app.epoll.run();
        }
    }

    return 0;
}
