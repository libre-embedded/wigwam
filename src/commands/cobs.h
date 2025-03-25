#pragma once

/* third-party */
#include "coral/cli/CommandLineApp.h"

namespace Wigwam
{

void cobs_entry(Coral::CommandLine &cli);
void register_cobs_commands(Coral::CommandLineApp &app);

} // namespace Wigwam
