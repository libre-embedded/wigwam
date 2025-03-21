/* internal */
#include "WigwamApp.h"

/* toolchain */
#include <fcntl.h>

int main(int argc, const char **argv)
{
    using namespace Wigwam;

    WigwamApp app;
    app.setup_signal_handling();

    assert(argc == 2);

    int serial_port = open(argv[1], O_RDWR);
    {
        Coral::Termios term = Coral::Termios(serial_port);
        Coral::fd_info(term.fd);
    }

    return 0;
}
