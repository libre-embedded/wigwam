/* third-party */
#include "coral/cli/Termios.h"
#include "coral/cli/text.h"

/* internal */
#include "app.h"
#include "cobs.h"

/* linux */
#include <fcntl.h>
#include <termios.h>

namespace Wigwam
{

void cobs_entry(Coral::CommandLine &cli)
{
    // arg 0 - string (file path)
    const char *path = cli.at<0>();
    assert(path);

    int port = open(path, O_RDWR);
    Coral::print_verb_name_condition(path, "open", port >= 0);
    assert(port >= 0);

    {
        Coral::Termios term = Coral::Termios(port);
        term.info();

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
    }
}

void register_cobs_commands(Coral::CommandLineApp &app)
{
    app.add_handler("cobs", cobs_entry,
                    "<device path> <baud rate> <rx port> <tx port> [<tx host> "
                    "(default: '127.0.0.1')]");
}

}; // namespace Wigwam
