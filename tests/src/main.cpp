// Note: this is AI gen
// The priority is on writing the library. The tests will be reviewed/rewritten later on (maybe), for now, this is
// alright.

#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"

#include <tstl/assert.hpp>

#include <string>

struct empty {};
struct with_empty {
    TSTL_NO_UNIQUE_ADDRESS empty e;
    int x;
};
static_assert(sizeof(with_empty) == sizeof(int));

TEST_CASE("TSTL_ASSERT evaluates only when enabled, TSTL_VERIFY always") {
    int n = 0;
    TSTL_ASSERT(++n > 0);
    TSTL_VERIFY(++n > 0);
    CHECK(n == (TSTL_ASSERTS ? 2 : 1));
}

TEST_CASE("set_panic_handler(nullptr) restores the default") {
    const auto original = tstl::panic_handler();
    tstl::set_panic_handler([](const char *, std::source_location) {});
    tstl::set_panic_handler(nullptr);
    CHECK(tstl::panic_handler() == original);
}

#if TSTL_ASAN
extern "C" int __asan_address_is_poisoned(void const volatile *addr);

TEST_CASE("ASan poisoning") {
    alignas(8) static char buf[16];
    TSTL_ASAN_POISON(buf, sizeof buf);
    CHECK(__asan_address_is_poisoned(buf));
    TSTL_ASAN_UNPOISON(buf, sizeof buf);
    CHECK_FALSE(__asan_address_is_poisoned(buf));
}
#endif

#if TSTL_OS_POSIX
# include <csignal>
# include <cstdio>
# include <sys/wait.h>
# include <unistd.h>

// Runs fn in a child process. Returns what it wrote to stderr if it aborted, "" otherwise.
template <class F>
std::string stderr_of_abort(F fn) {
    int fds[2];
    REQUIRE(pipe(fds) == 0);
    if (fork() == 0) {
        std::signal(SIGABRT, SIG_DFL); // replace doctest's crash handler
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

TEST_CASE("failed checks report the expression, message and caller's line") {
    const int line = __LINE__ + 1;
    const std::string out = stderr_of_abort([] { TSTL_VERIFY(1 + 1 == 3, "math"); });
    CHECK(out.find("assertion failed: 1 + 1 == 3 (math)") != std::string::npos);
    CHECK(out.find("main.cpp:" + std::to_string(line)) != std::string::npos);
    CHECK(stderr_of_abort([] { TSTL_VERIFY(false); }).find("assertion failed: false\n") != std::string::npos);
}

TEST_CASE("custom handler replaces the default and is not re-entered") {
    const std::string out = stderr_of_abort([] {
        tstl::set_panic_handler([](const char *msg, std::source_location) {
            std::fprintf(stderr, "custom: %s\n", msg);
            tstl::panic("again");
        });
        tstl::panic("first");
    });
    CHECK(out == "custom: first\n");
}
#endif
