/* third-party */
#include "coral/io/file_descriptors.h"
#include "coral/logging/macros.h"

/* internal */
#include "Terminal.h"

/* toolchain */
#include <sstream>

namespace Wigwam
{

Terminal::Terminal(int _fd, Epoll &_epoll, InputCallback _callback, bool echo,
                   bool canonical)
    : EpollBuffer<terminal_mtu, terminal_mtu, uint8_t>(_fd, _epoll, _callback),
      quit(false), term(_fd, false /* auto close */)
{
    /* Configure terminal. */
    LogErrnoIfNot(term.set_echo(echo));
    LogErrnoIfNot(term.set_canonical(canonical));

    /* Save state. */
    LogErrnoIfNot(esc_seq(7));
}

Terminal::~Terminal()
{
    /* Restore state. */
    LogErrnoIfNot(esc_seq(8));
}

} // namespace Wigwam
