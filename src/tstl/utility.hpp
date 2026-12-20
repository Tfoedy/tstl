/**
 * @file utility.hpp
 * @brief min, max, clamp and TSTL_DEFER.
 * to-do: rewrite defer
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
class defer {
public:
    explicit defer(F fn) noexcept : m_fn(std::move(fn)) {}
    ~defer() noexcept { m_fn(); }

    defer(const defer &) = delete;
    defer &operator=(const defer &) = delete;

private:
    F m_fn;
};

struct defer_tag {};

template <class F>
defer<F> operator+(defer_tag, F fn) noexcept {
    return defer<F>(std::move(fn));
}

} // namespace detail
} // namespace tstl

#define TSTL_DEFER auto TSTL_UNIQUE_NAME(tstl_defer_) = ::tstl::detail::defer_tag{} + [&]() noexcept
