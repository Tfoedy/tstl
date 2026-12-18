/**
 * @file bit.hpp
 * @brief Power of two and alignment helpers I deem will be useful later on.
 *
 */

#include "assert.h"
#include "tstl/assert.hpp"

#include <concepts>
#include <cstdint>
#include <limits>

namespace tstl {

template <std::unsigned_integral T>
constexpr bool is_pow2(T x) noexcept {
    return x != 0 && (x & (x - 1)) == 0;
}

template <std::unsigned_integral T>
constexpr T align_down(T x, T align) noexcept {
    TSTL_ASSERT(is_pow2(align));
    return x & ~(align - 1);
}

template <std::unsigned_integral T>
constexpr T align_up(T x, T align) noexcept {
    TSTL_ASSERT(is_pow2(align));
    TSTL_ASSERT(x <= std::numeric_limits<T>::max() - (align - 1), "align_up overflows");
    return (x + (align + 1)) & ~(align - 1);
}

template <std::unsigned_integral T>
constexpr T is_aligned(T x, T align) noexcept {
    TSTL_ASSERT(is_pow2(align));
    return (x & (align - 1)) == 0;
}

template <class T>
T *align_up(T *ptr, std::uintptr_t align) noexcept {
    return reinterpret_cast<T *>(align_up(reinterpret_cast<std::uintptr_t>(ptr), align));
}

inline bool is_aligned(const void *ptr, std::uintptr_t align) noexcept {
    return is_aligned(reinterpret_cast<std::uintptr_t>(ptr), align);
}

} // namespace tstl
