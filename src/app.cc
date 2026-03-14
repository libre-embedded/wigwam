/* internal */
#include "app.h"

namespace Wigwam
{

static Coral::PrintfLogger logger;

Coral::PrintfLogger &get_logger()
{
    return logger;
}

int invoke_main(Coral::CommandLineApp::CommandRegistration register_commands,
                int argc, const char **argv)
{
    static Coral::CommandLineApp::Processor::Buffer cli_input;

    logger.log("(built %s %s)\n", __DATE__, __TIME__);

    static const char *default_args[] = {"help"};
    const char *program = argv[0];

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
    logger.log("(%s) Nominal application exit.\n", program);
    fflush(stdout);
    fflush(stderr);
    return 0;
}

} // namespace Wigwam
