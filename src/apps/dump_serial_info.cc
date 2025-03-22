/* internal */
#include "WigwamApp.h"

/* toolchain */
#include <fcntl.h>

int main(int argc, const char **argv)
{
    (void)argc;
    (void)argv;
    using namespace Wigwam;

    WigwamApp app;
    app.setup_signal_handling();

    assert(argc == 2);
    int serial_port = open(argv[1], O_RDWR);
    {
        Coral::Termios term = Coral::Termios(serial_port);
        Coral::fd_info(term.fd);
    }

    /*
    const char *message = "Hello, world!\n";
    assert(write(fileno(stdin), message, strlen(message)) ==
           (ssize_t)strlen(message));
    */

    return 0;
}
