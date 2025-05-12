/* internal */
#include "unix.h"
#include "WigwamApp.h"
#include "generated/custom/struct_receiver.h"
#include "io/net/EpollDgram.h"

/* third-party */
#include "coral/logging/macros.h"

/* toolchain */
#include <sstream>

namespace Wigwam
{

static const char *message = "hello, world! (wigwam)";

void unix_entry(Coral::CommandLine &cli)
{
    /* Initialize application. */
    WigwamApp app;
    app.setup_signal_handling();

    const char *rx_name = cli.at<0>();
    LogReturnIfNot(rx_name);
    const char *tx_name = cli.at<1>();
    LogReturnIfNot(tx_name);

    /* Message interface. */
    StructReceiver receiver;

    /* Create connection. */
    EpollDgram<1024, 8> conn(app.epoll, rx_name, tx_name);
    conn.callback = [&receiver](const std::byte *data, std::size_t len) {
        receiver.handle_message<>(data, len);
    };

    receiver.struct1_handler = [](const decltype(receiver.struct1) &instance) {
        std::cout << "(struct1) field1=" << uint16_t(instance.field1) << ", ";
        std::cout << "field2=" << instance.field2 << ", ";
        std::cout << "field3=" << instance.field3 << ", ";
        std::cout << "field4=" << instance.field4 << std::endl;
    };
    receiver.struct2_handler = [](const decltype(receiver.struct2) &instance) {
        std::cout << "(struct2) field5=" << instance.field5 << ", ";
        std::cout << "field6=" << instance.field6 << ", ";
        std::cout << "field7=" << instance.field7 << ", ";
        std::cout << "field8=" << instance.field8 << std::endl;
    };

    receiver.non_struct = [](const std::byte *data, std::size_t len) {
        std::cout << "custom message: '";

        for (std::size_t i = 0; i < len; i++)
        {
            std::cout << char(data[i]);
        }

        std::cout << '\'' << std::endl;

        return len;
    };

    decltype(receiver.struct1) struct1_instance;
    struct1_instance.field2 = Enum1::C;
    struct1_instance.field3 = Enum2::D;

    decltype(receiver.struct2) struct2_instance;
    struct2_instance.field6 = Enum2::C;
    struct2_instance.field7 = Enum1::D;

    Coral::MessageBuffer<1024, 64> buffer;
    byte_array<1024> data;

    app.app = [&conn, &struct1_instance, &struct2_instance, &buffer,
               &data](int &timeout) {
        /* Run once per second. */
        // timeout = 1000;
        (void)timeout;

        /* Update values. */
        struct1_instance.field1++;
        struct1_instance.field4--;
        struct2_instance.field5++;
        struct2_instance.field8--;

        /* Capture structures. */
        {
            auto ctx = buffer.context();
            ctx.point<>(&struct1_instance);
            ctx.point<>(&struct2_instance);

            /* Custom message. */
            buffer.write<decltype(decltype(struct1_instance)::id)>(0);
            buffer.write_n((const std::byte *)message, strlen(message));
        }

        /* Copy encoded message into linear buffer and send. */
        std::size_t len = 0;
        LogReturnIfNot(ToBool(buffer.get_message(data.data(), len)));
        LogReturnIfNot(ToBool(conn.send_message(data.data(), len)));
    };

    /* Run application. */
    app.run();
}

void register_unix_commands(Coral::CommandLineApp &app)
{
    app.add_handler("unix", unix_entry, "<rx name> <tx name>");
}

} // namespace Wigwam
