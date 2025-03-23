/* third-party */
#include "coral/io/FdManager.h"

/* internal */
#include "Terminal.h"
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
        : fds(), epoll(), log(get_logger()), running(true), term(nullptr),
          cli(nullptr)
    {
    }

    ~WigwamApp()
    {
        if (term)
        {
            delete term;
        }
        if (cli)
        {
            delete cli;
        }
    }

    Coral::FdManager fds;
    Epoll epoll;
    Coral::PrintfLogger &log;
    bool running;
    Terminal *term;
    Coral::CommandLineApp *cli;
    Coral::CommandLineApp::Processor::Buffer cli_input;

    void setup_signal_handling(void);
    void setup_stdio_terminal(
        Coral::CommandLineApp::CommandRegistration register_commands);

    void run(void)
    {
        while (epoll.has_handlers() and running and
               (not term or not term->quit))
        {
            epoll.run();
        }
    }

  protected:
    void input_callback(Terminal::RxBuffer *buf);
};

} // namespace Wigwam
