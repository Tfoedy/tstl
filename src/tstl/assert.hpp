/**
 * @file assert.hpp
 * @brief Panics and assertions.
 * Panic room!
 *
 */

#pragma once
#include "platform.hpp"

#include <source_location>
#include <utility>

namespace tstl {
using panic_hndl = void (*)(const char *message, std::source_location loc);

void set_panic_handler(panic_hndl hndl) noexcept;
panic_hndl panic_handler() noexcept;

[[noreturn]] void panic(const char *msg, std::source_location loc = std::source_location::current()) noexcept;

namespace detail {
[[noreturn]] TSTL_NO_INLINE void assert_failed(const char *expr, const char *msg, std::source_location loc) noexcept;
} // namespace detail

} // namespace tstl

// The optional message must be a string literal: TSTL_ASSERT(engsize > 3.0, "only accepted engine size is over 3
// liters").

// the function always receives at least one string, which can be empty
#define TSTL_CHECK_IMPL(cond, ...)                                                                 \
    do {                                                                                           \
        if (!(cond)) [[unlikely]]                                                                  \
            ::tstl::detail::assert_failed(#cond, "" __VA_ARGS__, std::source_location::current()); \
    } while (0)

// Checked in every build.
#define TSTL_VERIFY(cond, ...) TSTL_CHECK_IMPL(cond, __VA_ARGS__)

// Checked when TSTL_ASSERTS is on. Otherwise the condition is not evaluated.
#if TSTL_ASSERTS
# define TSTL_ASSERT(cond, ...) TSTL_CHECK_IMPL(cond, __VA_ARGS__)
#else
# define TSTL_ASSERT(cond, ...) ((void)sizeof(!(cond)))
#endif

#if TSTL_ASSERTS
# define TSTL_UNREACHABLE(...)                                                                     \
     ::tstl::detail::assert_failed("unreachable", "" __VA_ARGS__, std::source_location::current())
#else
# define TSTL_UNREACHABLE(...) ::std::unreachable()
#endif
