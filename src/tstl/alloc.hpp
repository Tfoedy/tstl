/**
 * @file alloc.hpp
 * @brief Helpers around the allocation of the memory.
 *
 * Plain helpers panic when memory runs out. try_ helpers return the error. Freeing cannot fail.
 */

#pragma once
#include "tstl/allocator.hpp"
#include "tstl/types.hpp"
#include "tstl/view.hpp"

#include <limits>
#include <type_traits>

namespace tstl {
namespace detail {

[[noreturn]] void panic_out_of_memory(usize size, usize alignment, source_loc loc) noexcept;

} // namespace detail

inline alloc_result try_alloc_bytes(
    usize size,
    usize alignment,
    allocator a,
    alloc_init init = alloc_init::zeroed,
    source_loc loc = source_loc::current()) noexcept {
    return request(a, {.init = init, .size = size, .alignment = alignment, .loc = loc});
}

[[nodiscard]] inline void *alloc_bytes(
    usize size,
    usize alignment,
    allocator a,
    alloc_init init = alloc_init::zeroed,
    source_loc loc = source_loc::current()) noexcept {
    const alloc_result r = try_alloc_bytes(size, alignment, a, init, loc);
    if (r.err != alloc_error::none) {
        detail::panic_out_of_memory(size, alignment, loc);
    }
    return r.ptr;
}

inline void free_bytes(
    void *ptr,
    usize size,
    usize alignment,
    allocator a,
    source_loc loc = source_loc::current()) noexcept {
    (void)request(a, {.mode = alloc_mode::free, .alignment = alignment, .old_ptr = ptr, .old_size = size, .loc = loc});
}

inline void free_all(allocator a, source_loc loc = source_loc::current()) noexcept {
    if (request(a, {.mode = alloc_mode::free_all, .loc = loc}).err != alloc_error::none) {
        panic("this allocator does not support free_all", loc);
    }
}

inline alloc_result try_resize_bytes(
    void *ptr,
    usize old_size,
    usize new_size,
    usize alignment,
    allocator a,
    alloc_init init = alloc_init::zeroed,
    source_loc loc = source_loc::current()) noexcept {
    return request(
        a,
        {.mode = alloc_mode::resize,
         .init = init,
         .size = new_size,
         .alignment = alignment,
         .old_ptr = ptr,
         .old_size = old_size,
         .loc = loc});
}

[[nodiscard]] inline void *resize_bytes(
    void *ptr,
    usize old_size,
    usize new_size,
    usize alignment,
    allocator a,
    alloc_init init = alloc_init::zeroed,
    source_loc loc = source_loc::current()) noexcept {
    const alloc_result r = try_resize_bytes(ptr, old_size, new_size, alignment, a, init, loc);
    if (r.err != alloc_error::none) {
        detail::panic_out_of_memory(new_size, alignment, loc);
    }
    return r.ptr;
}

// True if the block now has new_size bytes at the same address.
[[nodiscard]] inline bool try_resize_bytes_in_place(
    void *ptr,
    usize old_size,
    usize new_size,
    usize alignment,
    allocator a,
    alloc_init init = alloc_init::zeroed,
    source_loc loc = source_loc::current()) noexcept {
    const alloc_result r = request(
        a,
        {.mode = alloc_mode::resize_in_place,
         .init = init,
         .size = new_size,
         .alignment = alignment,
         .old_ptr = ptr,
         .old_size = old_size,
         .loc = loc});
    return r.err == alloc_error::none;
}

// Memory is zeroed or uninitialized and no constructor runs, so default member initializers are not applied
// These are to be used for types where all-zero is avalid value, or write every element.

// Typed version of alloc_result. On error, items is empty.
template <class T>
struct [[nodiscard]] alloc_view_result {
    view<T> items;
    alloc_error err = alloc_error::none;
};

namespace detail {

template <class T>
concept raw_allocatable = std::is_trivially_copyable_v<T> && !std::is_const_v<T>;

// count * sizeof(T), or the largest usize when that overflows, which every allocator refuses as out_of_memory.
template <class T>
constexpr usize bytes_for(usize count) noexcept {
    constexpr usize max = std::numeric_limits<usize>::max();
    return count > max / sizeof(T) ? max : count * sizeof(T);
}

template <class T>
alloc_view_result<T> typed(alloc_result r, usize count) noexcept {
    if (r.err != alloc_error::none) {
        return {{}, r.err};
    }
    return {{static_cast<T *>(r.ptr), count}, alloc_error::none};
}

} // namespace detail

template <detail::raw_allocatable T>
alloc_view_result<T> try_alloc(
    usize count,
    allocator a,
    alloc_init init = alloc_init::zeroed,
    source_loc loc = source_loc::current()) noexcept {
    return detail::typed<T>(try_alloc_bytes(detail::bytes_for<T>(count), alignof(T), a, init, loc), count);
}

template <detail::raw_allocatable T>
[[nodiscard]] view<T> alloc(
    usize count,
    allocator a,
    alloc_init init = alloc_init::zeroed,
    source_loc loc = source_loc::current()) noexcept {
    return {static_cast<T *>(alloc_bytes(detail::bytes_for<T>(count), alignof(T), a, init, loc)), count};
}

template <detail::raw_allocatable T>
void free(view<T> items, allocator a, source_loc loc = source_loc::current()) noexcept {
    free_bytes(items.ptr, items.len * sizeof(T), alignof(T), a, loc);
}

template <detail::raw_allocatable T>
alloc_view_result<T> try_resize(
    view<T> items,
    usize new_count,
    allocator a,
    alloc_init init = alloc_init::zeroed,
    source_loc loc = source_loc::current()) noexcept {
    const usize new_size = detail::bytes_for<T>(new_count);
    return detail::typed<T>(
        try_resize_bytes(items.ptr, items.len * sizeof(T), new_size, alignof(T), a, init, loc),
        new_count);
}

template <detail::raw_allocatable T>
[[nodiscard]] view<T> resize(
    view<T> items,
    usize new_count,
    allocator a,
    alloc_init init = alloc_init::zeroed,
    source_loc loc = source_loc::current()) noexcept {
    const usize new_size = detail::bytes_for<T>(new_count);
    void *ptr = resize_bytes(items.ptr, items.len * sizeof(T), new_size, alignof(T), a, init, loc);
    return {static_cast<T *>(ptr), new_count};
}

} // namespace tstl
