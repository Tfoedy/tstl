/**
 * @file bit.hpp
 * @brief Power of two and alignment helpers I deem will be useful later on.
 *
 */

#pragma once
#include "assert.hpp"
#include "types.hpp"

#include <concepts>
#include <limits>

namespace tstl {

template <std::unsigned_integral T>
constexpr bool is_pow2(T x) noexcept {
    return x != 0 && (x & (x - 1)) == 0;
}

template <std::unsigned_integral T>
constexpr T align_down(T x, T align) noexcept {
    TSTL_ASSERT(is_pow2(align));
    return static_cast<T>(x & ~(align - 1));
}

template <std::unsigned_integral T>
constexpr T align_up(T x, T align) noexcept {
    TSTL_ASSERT(is_pow2(align));
    TSTL_ASSERT(x <= std::numeric_limits<T>::max() - (align - 1), "align_up overflows");
    return static_cast<T>((x + (align - 1)) & ~(align - 1));
}

template <std::unsigned_integral T>
constexpr bool is_aligned(T x, T align) noexcept {
    TSTL_ASSERT(is_pow2(align));
    return (x & (align - 1)) == 0;
}

template <std::unsigned_integral T>
constexpr T align_padding(T x, T align) noexcept {
    return static_cast<T>(align_up(x, align) - x);
}

template <class T>
T *align_down(T *ptr, uptr align) noexcept {
    return reinterpret_cast<T *>(align_down(reinterpret_cast<uptr>(ptr), align));
}

template <class T>
T *align_up(T *ptr, uptr align) noexcept {
    return reinterpret_cast<T *>(align_up(reinterpret_cast<uptr>(ptr), align));
}

inline bool is_aligned(const void *ptr, uptr align) noexcept {
    return is_aligned(reinterpret_cast<uptr>(ptr), align);
}

inline uptr align_padding(const void *ptr, uptr align) noexcept {
    return align_padding(reinterpret_cast<uptr>(ptr), align);
}

} // namespace tstl
