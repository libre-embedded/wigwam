/* third-party */
#include "coral/io/file_descriptors.h"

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
    assert(term.set_echo(echo));
    assert(term.set_canonical(canonical));

    /* Save state. */
    assert(esc_seq(7));
}

Terminal::~Terminal()
{
    /* Restore state. */
    assert(esc_seq(8));
}

} // namespace Wigwam
