/* internal */
#include "app.h"
#include "commands/cobs.h"

void register_commands(Coral::CommandLineApp &app)
{
    Wigwam::register_cobs_commands(app);
}

int main(int argc, const char **argv)
{
    return Wigwam::invoke_main(register_commands, argc, argv);
}
