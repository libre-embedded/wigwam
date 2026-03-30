#pragma once

/* third-party */
#include "coral/io/FdManager.h"

/* internal */
#include "app.h"
#include "io/Terminal.h"

/* linux */
#include <signal.h>
#include <sys/signalfd.h>

/* toolchain */
#include <chrono>

namespace Wigwam
{

inline std::chrono::milliseconds now(void)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch());
}

class WigwamApp
{
  public:
    using AppCallback = std::function<void(int &)>;

    WigwamApp()
        : fds(), epoll(), log(get_logger()), running(true), term(nullptr),
          cli(nullptr), app(nullptr), app_time(now()), timeout(1000)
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
    AppCallback app;
    std::chrono::milliseconds app_time;

    void setup_signal_handling(void);
    void setup_stdio_terminal(
        Coral::CommandLineApp::CommandRegistration register_commands);

    void run(void)
    {
        run_app();

        while (epoll.has_handlers() and running and
               (not term or not term->quit))
        {
            epoll.run(timeout);
            run_app();
            /*
            if (epoll.run(timeout) <= 0 and app)
            {
                app(timeout);
            }
            */
        }
    }

  protected:
    int timeout;
    void input_callback(Terminal::RxBuffer *buf);

    inline void run_app(void)
    {
        if (app)
        {
            auto time = now();
            if (time >= app_time + std::chrono::milliseconds(timeout))
            {
                // pass this to method?
                app_time = time;
                app(timeout);
            }
        }
    }
};

} // namespace Wigwam
