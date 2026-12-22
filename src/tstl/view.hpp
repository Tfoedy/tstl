/**
 * @file view.hpp
 * @brief Non-owning view over a contiguous run of elements; a pointer and the length.
 *
 * Algorithms operating on data are functions over views.
 */

#pragma once
#include "tstl/assert.hpp"
#include "tstl/types.hpp"

#include <concepts>
#include <type_traits>
#include <utility>

namespace tstl {
namespace detail {

// If an array of 'From' can be viewed as an array of 'To': int as const int, but not derived as base
// From (*)[] - pointer to an array of 'From' with unknown length
template <class From, class To>
concept array_convertible = std::is_convertible_v<From (*)[], To (*)[]>;

// element_t is the element type of the container, with const included
// std::declval<C &>() - pretend there is a C &, without making one
// decltype(expr) means "the type of this expression"
// decltype(c.data()) is int * for a container of ints, remove_pointer_t strips the *, int * -> int
template <class C>
using element_t = std::remove_pointer_t<decltype(std::declval<C &>().data())>;

// If given C &c would every line in the braces compile?
// If yes, that part of the concept is true, if any line wouldn't compile it's false.
//
// 1) has data() and len()
// 2) its elements can be viewed as T safely
//
// A view and a C-style array have no data(), so they never match, and use their own constructors.
template <class C, class T>
concept viewable_as = requires(C &c) {
    // compound requirement, c.len() must compile and its type must satisfy std::same_as
    // eg len() returning int doesn't work
    { c.len() } -> std::same_as<usize>;
} && array_convertible<element_t<C>, T>;
// show this syntax to a victorian-era kid and it will kill them

} // namespace detail

template <class T>
struct view {
    static_assert(std::is_object_v<T>, "view<T> needs an object type: not a reference, function or void");

    T *ptr = nullptr;
    usize len = 0;

    constexpr view() noexcept = default;

    constexpr view(T *p, usize n) noexcept : ptr(p), len(n) {
        TSTL_ASSERT(p != nullptr || n == 0, "view with a nullptr and a nonzero len");
    }

    // ----
    template <usize N>
    constexpr view(T (&arr)[N]) noexcept : ptr(arr), len(N) {}

    template <class U>
        requires detail::array_convertible<U, T>
    constexpr view(view<U> other) noexcept : ptr(other.ptr), len(other.len) {}

    template <class C>
        requires detail::viewable_as<C, T>
    constexpr view(C &c) noexcept : view(c.data(), c.len()) {}

    // Temporaries too, but only if the view is read-only
    //
    // sum(make_array()); - okay
    // view<const int> v = make_array(); - okay (but dangling pointer after the ;)
    // view<int> w = make_array(); - not okay, doesn't compile
    template <class C>
        requires(std::is_const_v<T> && detail::viewable_as<const C, T>)
    constexpr view(const C &c) noexcept : view(c.data(), c.len()) {}

    constexpr T *begin() const noexcept { return ptr; }
    constexpr T *end() const noexcept { return ptr + len; }

    constexpr T &operator[](usize i) const noexcept {
        TSTL_ASSERT(i < len, "view index out of range");
        return ptr[i];
    }
};

template <class T, usize N>
view(T (&)[N]) -> view<T>;

template <class C>
view(C &) -> view<detail::element_t<C>>;

// The count elements of v that start at offset.
template <class T>
constexpr view<T> slice(view<T> v, usize offset, usize count) noexcept {
    TSTL_ASSERT(offset <= v.len && count <= v.len - offset, "slice out of range");
    return {v.ptr + offset, count};
}

// Everything in v from offset to the end.
template <class T>
constexpr view<T> slice(view<T> v, usize offset) noexcept {
    TSTL_ASSERT(offset <= v.len, "slice out of range");
    return {v.ptr + offset, v.len - offset};
}

static_assert(sizeof(view<int>) == 16);
static_assert(std::is_trivially_copyable_v<view<int>>);

} // namespace tstl
