/**
 * @file utility.hpp
 * @brief min,max, clamp
 */

#pragma once

#include "assert.hpp"

#include <utility>

namespace tstl {

template <class T>
constexpr T min(T a, T b) noexcept {
    return b < a ? b : a;
}

template <class T>
constexpr T max(T a, T b) noexcept {
    return a < b ? b : a;
}

template <class T>
constexpr T clamp(T a, T b, T c) noexcept {
    TSTL_ASSERT(!(b < c));
}

namespace detail {} // namespace detail
} // namespace tstl
