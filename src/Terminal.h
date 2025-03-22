#pragma once

/* third-party */
#include "coral/buffer/FullDuplexBuffer.h"
#include "coral/cli/Termios.h"

/* internal */
#include "EpollMixin.h"

namespace Wigwam
{

static constexpr size_t terminal_mtu = 65536;

class Terminal : public Coral::FullDuplexBuffer<Terminal, terminal_mtu,
                                                terminal_mtu, uint8_t>,
                 public EpollMixin
{
  public:
    using InputCallback = std::function<void(RxBuffer *)>;

    Terminal(int _fd, Epoll &_epoll, InputCallback _callback);
    ~Terminal();

    inline bool puts(const char *message)
    {
        std::size_t len = strlen(message);
        return tx.try_push_n((const uint8_t *)message, len) == len;
    }

    inline bool puts(const std::string message)
    {
        return puts(message.data());
    }

    inline bool esc_seq(uint8_t value, uint8_t start = 0x1b)
    {
        uint8_t data[2] = {start, value};
        return tx.try_push_n(data, 2) == 2;
    }

    void service_tx_impl(TxBuffer *buf);
    void service_rx_impl(RxBuffer *buf);

    bool quit;

  protected:
    Coral::Termios term;
    InputCallback callback;

    void check_tx_empty(int _fd)
    {
        if (tx.empty() and sending)
        {
            assert(mod_sending(_fd, false));
        }
    }
};

} // namespace Wigwam
