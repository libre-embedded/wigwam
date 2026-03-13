#pragma once

/* third-party */
#include "coral/cli/CommandLineApp.h"

namespace Wigwam
{

void pcm_entry(Coral::CommandLine &cli);
void register_pcm_commands(Coral::CommandLineApp &app);

} // namespace Wigwam
