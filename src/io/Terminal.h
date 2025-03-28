#pragma once

/* third-party */
#include "coral/buffer/FullDuplexBuffer.h"
#include "coral/cli/Termios.h"

/* internal */
#include "EpollBuffer.h"

namespace Wigwam
{

static constexpr size_t terminal_mtu = 65536;

class Terminal : public EpollBuffer<terminal_mtu, terminal_mtu, uint8_t>
{
  public:
    Terminal(int _fd, Epoll &_epoll, InputCallback _callback,
             bool echo = false, bool canonical = false);
    ~Terminal();

    inline Coral::Result esc_seq(uint8_t value, uint8_t start = 0x1b)
    {
        uint8_t data[2] = {start, value};
        return tx.push_n(data, 2);
    }

    bool quit;

  protected:
    Coral::Termios term;
};

} // namespace Wigwam
