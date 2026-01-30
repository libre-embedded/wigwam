/* third-party */
#include "coral/buffer/PcBuffer.h"

/* internal */
#include "WigwamApp.h"
#include "app.h"
#include "cobs.h"
#include "generated/custom/struct_receiver.h"
#include "io/Serial.h"
#include "io/Termios.h"
#include "io/net/EpollDgram.h"
#include "io/termios_util.h"

namespace Wigwam
{

void cobs_entry(Coral::CommandLine &cli)
{
    /* Initialize application. */
    WigwamApp app;
    app.setup_signal_handling();

    /* Open device and create serial interface. */
    const char *path = cli.at<0>(&app.log);
    LogReturnIf(path == nullptr);
    LogReturnIfNot(app.fds.add_file_fd(path));
    Serial serial(app.fds[path], app.epoll);

    /* Set baud rate. */
    long baud = 0;
    LogReturnIfNot(cli.as_long<1>(baud, &app.log));
    LogReturnIfNot(serial.term.set_baud(baud));

    const char *rx_name = cli.at<2>();
    const char *tx_name = cli.at<3>();
    if (rx_name && tx_name)
    {
        LogErrnoIfNot(serial.term.make_raw());

        /* Create connection. */
        EpollDgram<1024, 8> conn(app.epoll, rx_name, tx_name);

        /* Forward all incoming unix-socket messages over serial. */
        conn.callback = [&serial](const std::byte *data, std::size_t len) {
            LogIfNot(serial.stage((const uint8_t *)data, len));
        };

        serial.set_message_callback(
            [&conn](const std::array<uint8_t, serial_mtu> &data,
                    std::size_t size) {
                /* Forward all messages to unix socket. */
                LogIfNot(
                    conn.send_message((const std::byte *)data.data(), size));
            });

        app.run();
    }
    else
    {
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
            [&app](const std::array<uint8_t, serial_mtu> &data,
                   std::size_t size) {
                if (app.term)
                {
                    app.term->puts("Got message: '");
                    app.term->tx.try_push_n(data.data(), size);
                    app.term->puts("'.\n");
                }
            });

        app.run();
    }
}

void register_cobs_commands(Coral::CommandLineApp &app)
{
    app.add_handler("cobs", cobs_entry,
                    "<device path> <baud rate> [<rx name> <tx name>]");
}

}; // namespace Wigwam
