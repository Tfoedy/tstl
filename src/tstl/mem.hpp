/**
 * @file mem.hpp
 * @brief Raw byte operations helper functions: copy_bytes, move_bytes, set_bytes and zero_bytes.
 */

#pragma once
#include "tstl/assert.hpp"
#include "tstl/types.hpp"

#include <cstring>

namespace tstl {

namespace detail {

inline bool bytes_overlap(const void *a, const void *b, usize n) noexcept {
    const uptr x = reinterpret_cast<uptr>(a);
    const uptr y = reinterpret_cast<uptr>(b);
    return x < y + n && y < x + n;
}

} // namespace detail

inline void copy_bytes(void *dst, const void *src, usize n) noexcept {
    if (n == 0) {
        return;
    }
    TSTL_ASSERT(dst != nullptr && src != nullptr);
    TSTL_ASSERT(!detail::bytes_overlap(dst, src, n), "copy_bytes ranges overlap, use move_bytes");
    std::memcpy(dst, src, n);
}

inline void move_bytes(void *dst, const void *src, usize n) noexcept {
    if (n == 0) {
        return;
    }
    TSTL_ASSERT(dst != nullptr && src != nullptr);
    std::memmove(dst, src, n);
}

inline void set_bytes(void *dst, byte value, usize n) noexcept {
    if (n == 0) {
        return;
    }
    TSTL_ASSERT(dst != nullptr);
    std::memset(dst, std::to_integer<int>(value), n);
}

inline void zero_bytes(void *dst, usize n) noexcept {
    set_bytes(dst, byte{0}, n);
}

} // namespace tstl
