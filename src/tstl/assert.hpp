/**
 * @file assert.hpp
 * @brief panic() and TSTL_ASSERT.
 */

#pragma once
#include "tstl/platform.hpp"

#include <source_location>

namespace tstl {

using source_loc = std::source_location;

// Prints the message and the caller's location to stderr and then aborts.
[[noreturn]] void panic(const char *message, source_loc loc = source_loc::current()) noexcept;

} // namespace tstl

// TSTL_ASSERT(cond) or TSTL_ASSERT(cond, "string literal")
// TSTL_ASSERT_AT(loc, cond, ...) reports loc instead
#if TSTL_DEBUG
# define TSTL_ASSERT(cond, ...) ((cond) ? (void)0 : ::tstl::panic("assertion failed: (" #cond ") " __VA_ARGS__))
# define TSTL_ASSERT_AT(loc, cond, ...)                                                    \
     ((cond) ? (void)0 : ::tstl::panic("assertion failed: (" #cond ") " __VA_ARGS__, loc))
#else
# define TSTL_ASSERT(cond, ...) ((void)sizeof(!(cond)))
# define TSTL_ASSERT_AT(loc, cond, ...) ((void)sizeof(!(cond)))
#endif
