/**
 * @file alloc.cpp
 * @brief The panic of the plain allocation helpers.
 */

#include "tstl/alloc.hpp"

#include <cstdio>

namespace tstl::detail {

void panic_out_of_memory(usize size, usize alignment, source_loc loc) noexcept {
    char message[128];
    std::snprintf(message, sizeof message, "out of memory (size %zu, alignment %zu)", size, alignment);
    panic(message, loc);
}

} // namespace tstl::detail
