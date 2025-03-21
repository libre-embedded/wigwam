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

    app.setup_stdio_terminal();
    if (app.term) {
        app.term->info();
    }

    while (app.epoll.has_handlers() and app.running)
    {
        app.epoll.run();
    }

    return 0;
}
