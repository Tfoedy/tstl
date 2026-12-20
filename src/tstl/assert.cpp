/**
 * @file assert.cpp
 * @brief The default panic handler, panic() and the assertion failure path.
 */

#include "tstl/assert.hpp"

#include <cstdio>
#include <cstdlib>

#if TSTL_OS_WINDOWS
# define WIN32_LEAN_AND_MEAN
# define NOMINMAX
# include <windows.h>
#endif

namespace tstl {

namespace {

void default_panic_handler(const char *message, std::source_location location) {
    char buffer[1024];
    std::snprintf(
        buffer,
        sizeof buffer,
        "[tstl] panic: %s\n    at %s:%u (%s)\n",
        message,
        location.file_name(),
        static_cast<unsigned>(location.line()),
        location.function_name());
    std::fputs(buffer, stderr);
    std::fflush(stderr);
#if TSTL_OS_WINDOWS
    OutputDebugStringA(buffer);
#endif
}

panic_procedure g_panic_handler = default_panic_handler;

} // namespace

void set_panic_handler(panic_procedure handler) noexcept {
    g_panic_handler = handler ? handler : default_panic_handler;
}

panic_procedure panic_handler() noexcept {
    return g_panic_handler;
}

[[noreturn]] void panic(const char *message, std::source_location location) noexcept {
    thread_local bool panicking = false;
    if (!panicking) {
        panicking = true;
        g_panic_handler(message, location);
    }
    std::abort();
}

namespace detail {

[[noreturn]] void assert_failed(const char *expression, const char *message, std::source_location location) noexcept {
    char buffer[1024];
    if (message[0] != '\0') {
        std::snprintf(buffer, sizeof buffer, "assertion failed: %s (%s)", expression, message);
    } else {
        std::snprintf(buffer, sizeof buffer, "assertion failed: %s", expression);
    }
    panic(buffer, location);
}

} // namespace detail

} // namespace tstl
