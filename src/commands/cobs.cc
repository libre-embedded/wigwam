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

    // arg 0 - string (file path)
    const char *path = cli.at<0>(&app.log);
    assert(app.fds.add_file_fd(path));

    Serial serial(app.fds[path], app.epoll);

    // register a callback to print received messages (echo them back?)

    /* Set baud rate. */
    long baud;
    assert(cli.as_long<1>(baud, &app.log));
    assert(serial.term.set_baud(baud));

    /* Set up runtime command-line interface. */
    app.setup_stdio_terminal([&serial](Coral::CommandLineApp &cli) {
        cli.add_handler(
            "info",
            [&serial](Coral::CommandLine &input) {
                (void)input;
                serial.term.info();
                // print tx/rx and/or buffer stats?
            },
            "print tty info");

        cli.add_handler(
            "hello",
            [&serial](Coral::CommandLine &input) {
                (void)input;

                const char *message = "Hello, world!";

                // could source from arguments

                serial.stage(message);
            },
            "send a simple message");

        // handler for setting baud

        // handler for sending message
    });

    serial.set_message_callback(
        [&app](const std::array<uint8_t, serial_mtu> &data, std::size_t size) {
            /* Should control this with some kind of debug flag. */
            if (app.term)
            {
                app.term->puts("Got message: '");
                app.term->tx.try_push_n(data.data(), size);
                app.term->puts("'.\n");
            }

            /* Should check for an 'echo' option. */

            // forward over udp
        });

    // arg 2 - uint16 (udp rx)
    // start listening for messages

    // arg 3 - uint16
    // arg 4 - string (default '127.0.0.1')
    // what are the DNS interfaces?

    /* Run application. */
    app.run();
}

void register_cobs_commands(Coral::CommandLineApp &app)
{
    app.add_handler("cobs", cobs_entry,
                    "<device path> <baud rate> <rx port> <tx port> [<tx host> "
                    "(default: '127.0.0.1')]");
}

}; // namespace Wigwam
