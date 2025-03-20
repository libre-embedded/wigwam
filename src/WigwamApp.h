/* third-party */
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
    WigwamApp() : fds(), epoll(), log(get_logger()), running(true)
    {
    }

    Coral::FdManager fds;
    Epoll epoll;
    Coral::PrintfLogger &log;
    bool running;

    void setup_signal_handling(void);
};

} // namespace Wigwam
