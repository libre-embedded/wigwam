/* third-party */
#include "coral/buffer/PcBuffer.h"
#include "coral/cli/Termios.h"
#include "coral/cli/termios_util.h"

/* internal */
#include "Serial.h"
#include "WigwamApp.h"
#include "app.h"
#include "cobs.h"

namespace Wigwam
{

void cobs_entry(Coral::CommandLine &cli)
{
    /* Initialize application. */
    WigwamApp app;
    app.setup_signal_handling();
    app.setup_stdio_terminal();

    // arg 0 - string (file path)
    const char *path = cli.at<0>(&app.log);
    assert(app.fds.add_file_fd(path));

    Serial serial(app.fds[path], app.epoll);

    // arg 1 - baud rate
    long baud;
    assert(cli.as_long<1>(baud, &app.log));
    assert(serial.set_baud(baud));
    serial.term.info();

    /* turn on echo for now */
    serial.echo = true;

    // demo receiving characters (epoll?)

    // arg 2 - uint16 (udp rx)
    // start listening for messages

    // arg 3 - uint16
    // arg 4 - string (default '127.0.0.1')
    // what are the DNS interfaces?

    /* Run application. */
    while (app.epoll.has_handlers() and app.running)
    {
        app.epoll.run();
    }
}

void register_cobs_commands(Coral::CommandLineApp &app)
{
    app.add_handler("cobs", cobs_entry,
                    "<device path> <baud rate> <rx port> <tx port> [<tx host> "
                    "(default: '127.0.0.1')]");
}

}; // namespace Wigwam
