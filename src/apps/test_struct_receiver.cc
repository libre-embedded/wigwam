#include "coral/buffer/MessageBuffer.h"
#include "coral/logging/macros.h"
#include "generated/custom/struct_receiver.h"
#include <iostream>

int main()
{
    using namespace Wigwam;

    int result = 0;
    StructReceiver receiver;

    receiver.struct1_handler =
        [&result](const decltype(receiver.struct1) &instance) {
            std::cout << "struct1.field1 " << instance.field1 << std::endl;
            std::cout << "struct1.field2 " << instance.field2 << std::endl;
            std::cout << "struct1.field3 " << instance.field3 << std::endl;
            std::cout << "struct1.field4 " << instance.field4 << std::endl;

            result = (instance.field1 == 0x41) ? 0 : 1;
            LogIf(result);
            result = (instance.field2 == Enum1::C) ? 0 : 1;
            LogIf(result);
            result = (instance.field3 == Enum2::D) ? 0 : 1;
            LogIf(result);
            result = (instance.field4 == -256) ? 0 : 1;
            LogIf(result);
        };

    receiver.struct2_handler =
        [&result](const decltype(receiver.struct2) &instance) {
            std::cout << "struct2.field5 " << instance.field5 << std::endl;
            std::cout << "struct2.field6 " << instance.field6 << std::endl;
            std::cout << "struct2.field7 " << instance.field7 << std::endl;
            std::cout << "struct2.field8 " << instance.field8 << std::endl;

            result = (instance.field5 == 65536) ? 0 : 1;
            LogIf(result);
            result = (instance.field6 == Enum2::C) ? 0 : 1;
            LogIf(result);
            result = (instance.field7 == Enum1::D) ? 0 : 1;
            LogIf(result);
            result = (instance.field8 == -100) ? 0 : 1;
            LogIf(result);
        };

    receiver.non_struct = [](const std::byte *data, std::size_t len) {
        std::cout << "custom message: ";

        for (std::size_t i = 0; i < len; i++)
        {
            std::cout << char(data[i]);
        }

        std::cout << std::endl;

        return len;
    };

    receiver.handle_message<>(nullptr, 0);

    decltype(receiver.struct1) struct1_instance;
    struct1_instance.field1 = 0x41;
    struct1_instance.field2 = Enum1::C;
    struct1_instance.field3 = Enum2::D;
    struct1_instance.field4 = -256;

    decltype(receiver.struct2) struct2_instance;
    struct2_instance.field5 = 65536;
    struct2_instance.field6 = Enum2::C;
    struct2_instance.field7 = Enum1::D;
    struct2_instance.field8 = -100;

    Coral::MessageBuffer<1024, 64> buffer;
    byte_array<1024> data;
    std::size_t len = 0;

    {
        auto ctx = buffer.context();
        ctx.point<decltype(struct1_instance), std::endian::little>(
            &struct1_instance);
        ctx.point<decltype(struct2_instance), std::endian::little>(
            &struct2_instance);
    }
    LogReturnValIfNot(ToBool(buffer.get_message(data.data(), len)), 1);

    std::cout << "little endian messages" << std::endl;
    receiver.handle_message<std::endian::little>(data.data(), len);
    LogReturnValIf(receiver.dropped_messages, 1);
    LogReturnValIf(receiver.dropped_bytes, 1);

    {
        auto ctx = buffer.context();
        ctx.point<decltype(struct1_instance), std::endian::big>(
            &struct1_instance);
        ctx.point<decltype(struct2_instance), std::endian::big>(
            &struct2_instance);
    }
    LogReturnValIfNot(ToBool(buffer.get_message(data.data(), len)), 1);

    std::cout << "big endian messages" << std::endl;
    receiver.handle_message<std::endian::big>(data.data(), len);
    LogReturnValIf(receiver.dropped_messages, 1);
    LogReturnValIf(receiver.dropped_bytes, 1);

    // test sending a custom message through

    std::cout << ((result) ? "fail" : "success") << std::endl;
    return result;
}
