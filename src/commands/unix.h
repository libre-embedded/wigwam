#pragma once

/* third-party */
#include "coral/cli/CommandLineApp.h"

namespace Wigwam
{

void unix_entry(Coral::CommandLine &cli);
void register_unix_commands(Coral::CommandLineApp &app);

} // namespace Wigwam
