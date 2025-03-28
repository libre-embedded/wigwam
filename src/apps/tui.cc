/* internal */
#include "WigwamApp.h"
#include "io/Terminal.h"

/* toolchain */
#include <sstream>

int main(int argc, const char **argv)
{
    (void)argc;
    (void)argv;
    using namespace Wigwam;

    WigwamApp app;
    app.setup_signal_handling();
    app.setup_stdio_terminal([](Coral::CommandLineApp &cli) { (void)cli; });
    app.run();

    return 0;
}
