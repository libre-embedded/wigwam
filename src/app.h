#pragma once

/* third-party */
#include "coral/cli/CommandLineApp.h"

namespace Wigwam
{

int invoke_main(Coral::CommandLineApp::CommandRegistration register_commands,
                int argc, const char **argv);

Coral::PrintfLogger &get_logger();

} // namespace Wigwam
