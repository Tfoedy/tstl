/**
 * @file utility.hpp
 * @brief min, max, clamp and TSTL_DEFER.
 */

#pragma once

#include "tstl/assert.hpp"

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
constexpr T clamp(T x, T lo, T hi) noexcept {
    TSTL_ASSERT(!(hi < lo));
    return x < lo ? lo : (hi < x ? hi : x);
}

namespace detail {

template <class F>
struct defer {
    F fn;

    defer(F f) noexcept : fn(std::move(f)) {}
    ~defer() noexcept { fn(); }

    defer(const defer &) = delete;
    defer &operator=(const defer &) = delete;
};

} // namespace detail
} // namespace tstl

#define TSTL_CONCAT_IMPL(a, b) a##b
#define TSTL_CONCAT(a, b) TSTL_CONCAT_IMPL(a, b)
#define TSTL_DEFER const ::tstl::detail::defer TSTL_CONCAT(tstl_defer_, __LINE__) = [&]() noexcept
