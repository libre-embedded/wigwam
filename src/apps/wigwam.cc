/* third-party */
#include "coral/cli/CommandLineApp.h"

static Coral::PrintfLogger logger;
static Coral::CommandLineApp::Processor::Buffer cli_input;

void register_commands(Coral::CommandLineApp &app)
{
    /*
     * Register sub-command for COBS interface. Implement these in regular
     * package sources.
     */
    (void)app;
}

static const char *default_args[] = {"help"};

int main(int argc, const char **argv)
{
    if (argc <= 1)
    {
        argv = default_args;
        argc = 1;
        logger.log("No arguments provided, using default '%s'.\n",
                   default_args[0]);
    }
    else
    {
        /* Ignore the path to this program. */
        argv++;
        argc--;
    }

    Coral::CommandLineApp app(register_commands, cli_input, &logger);
    app.process(argv, argc);

    return 0;
}
