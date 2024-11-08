/* third-party */
#include "coral/cli/CommandLine.h"

static Coral::PrintfLogger logger;

int main(int argc, const char **argv)
{
    logger.log("What's good %s!\n", "y'all");

    Coral::ElementCommandLine<> cli(argv, argc, &logger);
    (void)cli;

    bool test;
    cli.as_bool<0>(test);

    return 0;
}
