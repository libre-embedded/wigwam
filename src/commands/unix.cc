/* internal */
#include "unix.h"
#include "WigwamApp.h"
#include "io/net/EpollDgram.h"

/* toolchain */
#include <sstream>

namespace Wigwam
{

void unix_entry(Coral::CommandLine &cli)
{
    /* Initialize application. */
    WigwamApp app;
    app.setup_signal_handling();

    const char *rx_name = cli.at<0>();
    LogReturnIfNot(rx_name);
    const char *tx_name = cli.at<1>();
    LogReturnIfNot(tx_name);

    /* Create connection. */
    EpollDgram<1024, 8> conn(app.epoll, rx_name, tx_name);
    conn.callback = [&conn](const std::byte *data, std::size_t len) {
        // todo
        conn.send_message(data, len);
    };

    int iteration = 0;

    app.app = [&iteration, &conn](int &timeout) {
        /* Run once per second. */
        // timeout = 1000;
        (void)timeout;

        // time to send some struct messages

        std::ostringstream stream;

        stream << "test " << iteration;

        auto raw = stream.str();
        conn.send_message((const std::byte *)raw.c_str(), raw.length());

        iteration++;
    };

    /* Run application. */
    app.run();
}

void register_unix_commands(Coral::CommandLineApp &app)
{
    app.add_handler("unix", unix_entry, "<rx name> <tx name>");
}

} // namespace Wigwam
