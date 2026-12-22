#pragma once
#include <tstl/platform.hpp>

#if !TSTL_OS_WINDOWS
# include "doctest.h"

# include <csignal>
# include <string>

# include <sys/wait.h>
# include <unistd.h>

template <class F>
std::string stderr_of_abort(F fn) {
    int fds[2];
    REQUIRE(pipe(fds) == 0);
    if (fork() == 0) {
        std::signal(SIGABRT, SIG_DFL);
        dup2(fds[1], STDERR_FILENO);
        fn();
        _exit(0);
    }
    close(fds[1]);
    std::string out;
    char buf[256];
    for (ssize_t n; (n = read(fds[0], buf, sizeof buf)) > 0;) {
        out.append(buf, static_cast<std::size_t>(n));
    }
    close(fds[0]);
    int status = 0;
    wait(&status);
    return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT ? out : "";
}
#endif
