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

        Coral::print_verb_name_condition(
            "fd", "set blocking",
            ToBool(Coral::fd_set_blocking_state(term.fd)),
            true /* show_errno */, true /* error_only */);

        Coral::fd_info(term.fd);

        speed_t speed;
        Coral::print_verb_name_condition(
            "baud", "convert", ToBool(Coral::baud_to_speed(115200, speed)),
            true /* show_errno */, true /* error_only */);
        Coral::print_verb_name_condition(
            "baud", "set", cfsetspeed(&term.current, speed) == 0,
            true /* show_errno */, true /* error_only */);
        Coral::print_verb_name_condition(
            "echo", "disable", ToBool(term.set_echo(false)),
            true /* show_errno */, true /* error_only */);
        Coral::print_verb_name_condition(
            "canonical", "disable", ToBool(term.set_canonical(false)),
            true /* show_errno */, true /* error_only */);
        Coral::print_verb_name_condition(
            "term", "set attrs", ToBool(term.setattrs()),
            true /* show_errno */, true /* error_only */);
        term.info();

        const char *message = "TEST MESSAGE\r\n";
        std::cout << write(serial_port, message, strlen(message)) << std::endl;

        Coral::print_verb_name_condition(
            "handler", "add", app.epoll.event_handler(term.fd, echo_handler),
            true /* show_errno */, true /* error_only */);
        app.epoll.add(term.fd, EPOLLIN);

        while (app.epoll.has_handlers() and app.running)
        {
            app.epoll.run();
        }
    }

    return 0;
}
