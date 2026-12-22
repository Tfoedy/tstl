/**
 * @file bit.hpp
 * @brief Power of two and alignment operations on sizes and pointers.
 */

#pragma once
#include "tstl/assert.hpp"
#include "tstl/types.hpp"

#include <limits>

namespace tstl {

constexpr bool is_pow2(usize x) noexcept {
    return x != 0 && (x & (x - 1)) == 0;
}

constexpr usize align_down(usize x, usize align) noexcept {
    TSTL_ASSERT(is_pow2(align));
    return x & ~(align - 1);
}

constexpr usize align_up(usize x, usize align) noexcept {
    TSTL_ASSERT(x <= std::numeric_limits<usize>::max() - (align - 1), "align_up overflows");
    return align_down(x + (align - 1), align);
}

inline bool is_aligned(const void *ptr, usize align) noexcept {
    const uptr address = reinterpret_cast<uptr>(ptr);
    return align_down(address, align) == address;
}

// How many bytes past ptr the next aligned address is.
inline usize align_padding(const void *ptr, usize align) noexcept {
    const uptr address = reinterpret_cast<uptr>(ptr);
    return align_up(address, align) - address;
}

} // namespace tstl
