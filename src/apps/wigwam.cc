/* internal */
#include "app.h"

/* linux */
#include <termios.h>

void cobs_entry(Coral::CommandLine &cli)
{
    (void)cli;

    // arg 0 - string (file path)
    const char *path = cli.at<0>();

    // do we need to convert an into to one of these enum instances??
    Wigwam::get_logger().log("%u\n", B0);
    Wigwam::get_logger().log("%u\n", B115200);
    Wigwam::get_logger().log("%u\n", B1152000);

    // arg 1 - uint64 (baud rate)
    // open file, set baud rate + setup fd read hook

    // arg 2 - uint16 (udp rx)
    // start listening for messages

    // arg 3 - uint16
    // arg 4 - string (default '127.0.0.1')
    // what are the DNS interfaces?

    /* parse args out of CLI, pass to strictly-typed entry */
    if (path)
    {
        // do stuff
    }
}

void register_commands(Coral::CommandLineApp &app)
{
    app.add_handler("cobs", cobs_entry,
                    "<device path> <baud rate> <rx port> <tx port> [<tx host> "
                    "(default: '127.0.0.1')]");
}

int main(int argc, const char **argv)
{
    return Wigwam::invoke_main(register_commands, argc, argv);
}
