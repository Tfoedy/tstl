/**
 * @file view.hpp
 * @brief Non-owning view over a contiguous slice or span or elements; a pointer and the length.
 *
 * Algorithms operating on data are free functions over views.
 */

#pragma once
#include "tstl/assert.hpp"
#include "tstl/types.hpp"

#include <concepts>
#include <type_traits>

namespace tstl {
template <class T>
struct view;

namespace detail {

// if can be converted from type 'From' to 'To'
template <class From, class To>
// From (*)[] - pointer to an array of 'From' with unknown length
concept array_convertible = std::is_convertible_v<From (*)[], To (*)[]>;

// is_view<view<float>> is true, is_view<int> is false
template <class T>
inline constexpr bool is_view = false;
template <class T>
inline constexpr bool is_view<view<T>> = true;

// If given C &c would every line in the braces compile?
// If yes, the concept is true, if any line wouldn't compile it's false.
template <class C>
concept contiguous_container = requires(C &c) {
    // decltype(expr) means "the type of this expression"
    // // delctype(c.data()) is int* for container of ints
    requires std::is_pointer_v<decltype(c.data())>;
    // compound requirement, c.len() must compile and its type must satisfy std::same_as
    // eg len() returning int doesn't work
    { c.len() } -> std::same_as<usize>;
};

// container_element_t is the elemnt type of the container, with const included
template <class C>
using container_element_t = std::remove_pointer_t<decltype(std::declval<C &>().data())>;

// remove_reference strips & or &&, const arr& -> const arr, remove_cvref_t string const
// 1) isn't a view
// 2) isn't a C-style array
// 3) had data() and len()
// 4) its elements can be viewed as T safely
// 5) it's a named object or the view is read-only
//
// sum(make_array()); - okay
// view<const int> v = make_array() - okay (but danling pointer after ; as per rule 5.)
// view<int> w = make_array(); - not okay
template <class C, class T>
concept view_source = !is_view<std::remove_cvref_t<C>>
                   && !std::is_array_v<std::remove_reference_t<C>>
                   && contiguous_container<std::remove_reference_t<C>>
                   && array_convertible<container_element_t<std::remove_reference_t<C>>, T>
                   && (std::is_lvalue_reference_v<C> || std::is_const_v<T>);
// show this syntax to a victorian-era kid and it will kill them

} // namespace detail

template <class T>
struct view {
public:
    T *ptr = nullptr;
    usize len = 0;

public:
    constexpr T *begin() const noexcept { return ptr; }
    constexpr T *end() const noexcept { return ptr + len; }

    constexpr view() noexcept = default;

    constexpr view(T *p, usize n) noexcept : ptr(p), len(n) {
        TSTL_ASSERT(p != nullptr || n == 0, "view with a nullptr and a nonzero len");
    }

    // ----
    template <usize N>
    constexpr view(T (&arr)[N]) noexcept : ptr(arr), len(N) {}

    template <class U>
        requires(!std::is_same_v<U, T> && detail::array_convertible<U, T>)
    constexpr view(view<U> other) noexcept : ptr(other.ptr), len(other.len) {}

    template <class C>
        requires detail::view_source<C, T>
    constexpr view(C &&c) noexcept : view(c.data(), c.len()) {}

    constexpr T &operator[](usize i) const noexcept {
        TSTL_ASSERT(i < len, "view index out of range");
        return ptr[i];
    }

    static_assert(std::is_object_v<T>, "view<T> needs an object type: not a reference, function or void");
};

template <class T, usize N>
view(T (&)[N]) -> view<T>;

template <class C>
    requires(detail::contiguous_container<std::remove_reference_t<C>> && !detail::is_view<std::remove_cvref_t<C>>)
view(C &&) -> view<detail::container_element_t<std::remove_reference_t<C>>>;

static_assert(sizeof(view<int>) == 16);
static_assert(std::is_trivially_copyable_v<view<int>>);

} // namespace tstl
