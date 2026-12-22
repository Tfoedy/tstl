/**
 * @file assert.cpp
 * @brief panic().
 */

#include "tstl/assert.hpp"

#include <cstdio>
#include <cstdlib>

namespace tstl {

void panic(const char *message, source_loc loc) noexcept {
    std::fprintf(
        stderr,
        "[tstl] panic: %s\n    at %s:%u (%s)\n",
        message,
        loc.file_name(),
        static_cast<unsigned>(loc.line()),
        loc.function_name());
    std::abort();
}

} // namespace tstl
