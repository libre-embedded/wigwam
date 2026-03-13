#include "commands/pcm.h"
int main(int argc, const char **argv)
{
    Coral::CommandLine cli(argv, argc);
    Wigwam::pcm_entry(cli);
    return 0;
}
