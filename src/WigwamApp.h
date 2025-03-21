/* third-party */
#include "coral/cli/Termios.h"
#include "coral/io/FdManager.h"

/* internal */
#include "EpollManager.h"
#include "app.h"

/* linux */
#include <signal.h>
#include <sys/signalfd.h>

namespace Wigwam
{

class WigwamApp
{
  public:
    WigwamApp()
        : fds(), epoll(), log(get_logger()), running(true), term(nullptr)
    {
    }

    ~WigwamApp()
    {
        if (term)
        {
            delete term;
        }
    }

    Coral::FdManager fds;
    Epoll epoll;
    Coral::PrintfLogger &log;
    bool running;
    Coral::Termios *term;

    void setup_signal_handling(void);
    void setup_stdio_terminal(void);
};

} // namespace Wigwam
