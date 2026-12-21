/**
 * @file allocator.hpp
 * @brief The allocator interface, its contract and the allocation helpers.
 *
 *
 * An allocator is a value of two pointers, a procedure and the instance it acts on. One
 * procedure serves every request through alloc_mode.
 *
 * The allocator contract
 * ----------------------
 * ----------------------
 *
 * General
 * -------
 * - A procedure never panics, asserts or throws. Every outcome is an alloc_result.
 *   Success is always err == none.
 * - ptr is nullptr unless the mode returns a block (alloc, resize, resize_in_place
 *   on success). Every failure returns {nullptr, err}.
 * - A failed request changes nothing. The allocator's state and every live block
 *   stay as they were.
 * - Fields a mode does not list below are ignored and may hold anything.
 * - alignment must be a power of two (>= 1), or the result is invalid_argument.
 *   A block is freed and resized with the same alignment it was allocated with.
 * - old_size is the block's size from its latest alloc or resize.
 * - old_ptr, old_size and alignment must describe a live block from this allocator.
 *   Anything else is a caller bug. An allocator may detect it and return
 *   invalid_pointer (changing nothing), but is not required to; undetected misuse
 *   is undefined behaviour.
 * - An allocator is used from one thread at a time.
 *
 * Zeroing
 * -------
 * New bytes are zeroed unless flags has non_zeroed. "New" means the whole block
 * on alloc, and the bytes past old_size when a resize grows a block. Bytes a block
 * already had are never touched.
 *
 * Modes
 * -----
 * alloc            reads size, alignment, flags
 *     size == 0 -> {nullptr, none}.
 *     Otherwise a block of at least `size` bytes aligned to `alignment`,
 *     or out_of_memory.
 *
 * free             reads old_ptr, old_size, alignment
 *     old_ptr == nullptr -> {nullptr, none}.
 *     Ends the block's lifetime. An allocator may skip reclaiming the space
 *     (fixed_buffer reclaims only the last block) and that still counts as success.
 *
 * free_all         reads nothing
 *     Ends the lifetime of every block from this allocator.
 *
 * resize           reads old_ptr, old_size, size, alignment, flags
 *     old_ptr == nullptr -> behaves as alloc.
 *     size == 0          -> behaves as free, returns {nullptr, none}.
 *     Otherwise returns a block of size bytes, possibly moved, whose first
 *     min(old_size, size) bytes match the old block. If it moved, the old block
 *     is freed. On failure the old block is still valid and unchanged.
 *
 * resize_in_place  reads old_ptr, old_size, size, alignment, flags
 *     Like resize, but the block never moves: success returns old_ptr.
 *     old_ptr == nullptr or size == 0 -> invalid_argument.
 *     Cannot grow where it is -> out_of_memory.
 *     *
 * query_features   reads old_ptr, as an alloc_features* to write into
 *     old_ptr == nullptr -> invalid_argument.
 *     Writes the set of modes the procedure accepts. Every allocator supports
 *     query_features. A bit means "accepted and follows this contract", not
 *     "reclaims memory".
 *
 * A mode the allocator does not support returns mode_unsupported and changes nothing.
 */

#pragma once
#include "tstl/assert.hpp"
#include "tstl/types.hpp"
#include "tstl/view.hpp"

#include <limits>
#include <source_location>
#include <type_traits>

namespace tstl {

enum class alloc_error : u8 {
    none,
    out_of_memory,
    mode_unsupported,
    invalid_pointer,
    invalid_argument
};

enum class alloc_mode : u8 {
    alloc,
    free,
    free_all,
    resize,
    resize_in_place,
    query_features
};

enum class alloc_flags : u8 {
    none = 0,
    non_zeroed = 1 << 0
};

constexpr bool has_flag(alloc_flags flags, alloc_flags flag) noexcept {
    return (static_cast<u8>(flags) & static_cast<u8>(flag)) != 0;
}

using alloc_features = u32;

constexpr alloc_features feature_bit(alloc_mode mode) noexcept {
    return alloc_features{1} << static_cast<u32>(mode);
}

constexpr bool has_feature(alloc_features features, alloc_mode mode) noexcept {
    return (features & feature_bit(mode)) != 0;
}

struct alloc_request {
    alloc_mode mode = alloc_mode::alloc;
    alloc_flags flags = alloc_flags::none;
    usize size = 0;
    usize alignment = 0;
    void *old_ptr = nullptr;
    usize old_size = 0;
    std::source_location loc;
};

struct [[nodiscard]] alloc_result {
    void *ptr = nullptr;
    alloc_error err = alloc_error::none;
};

using alloc_procedure = alloc_result (*)(void *data, const alloc_request &req) noexcept;

struct allocator {
    alloc_procedure procedure = nullptr;
    void *data = nullptr;

    friend bool operator==(const allocator &, const allocator &) = default;
};

static_assert(sizeof(allocator) == 16);
static_assert(std::is_trivially_copyable_v<allocator>);

inline constexpr usize default_alignment = alignof(std::max_align_t);

// ---------
// ---------
// ---------

namespace detail {

[[noreturn]] TSTL_NO_INLINE inline void alloc_failed(alloc_error err, std::source_location loc) noexcept {
    switch (err) {
        case alloc_error::out_of_memory:
            panic("allocation failed: out_of_memory", loc);
        case alloc_error::mode_unsupported:
            panic("allocation failed: mode_unsupported", loc);
        case alloc_error::invalid_pointer:
            panic("allocation failed: invalid_pointer", loc);
        case alloc_error::invalid_argument:
            panic("allocation failed: invalid_argument", loc);
        case alloc_error::none:
            break;
    }
    panic("allocation failed: unknown error", loc);
}

inline alloc_result call(allocator a, const alloc_request &req) noexcept {
    TSTL_ASSERT(a.procedure != nullptr, "allocator has no procedure");
    return a.procedure(a.data, req);
}

inline void check(alloc_error err, std::source_location loc) noexcept {
    if (err != alloc_error::none) [[unlikely]] {
        alloc_failed(err, loc);
    }
}

} // namespace detail

// HELPERS
inline alloc_result try_alloc_bytes(
    usize size,
    usize alignment,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    return detail::call(a, {alloc_mode::alloc, flags, size, alignment, nullptr, 0, loc});
}

[[nodiscard]] inline void *alloc_bytes(
    usize size,
    usize alignment,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    const alloc_result r = try_alloc_bytes(size, alignment, a, flags, loc);
    detail::check(r.err, loc);
    return r.ptr;
}

[[nodiscard]] inline alloc_error try_free_bytes(
    void *ptr,
    usize size,
    usize alignment,
    allocator a,
    std::source_location loc = std::source_location::current()) noexcept {
    return detail::call(a, {alloc_mode::free, alloc_flags::none, 0, alignment, ptr, size, loc}).err;
}

inline void free_bytes(
    void *ptr,
    usize size,
    usize alignment,
    allocator a,
    std::source_location loc = std::source_location::current()) noexcept {
    detail::check(try_free_bytes(ptr, size, alignment, a, loc), loc);
}

[[nodiscard]] inline alloc_error try_free_all(
    allocator a,
    std::source_location loc = std::source_location::current()) noexcept {
    return detail::call(a, {alloc_mode::free_all, alloc_flags::none, 0, 1, nullptr, 0, loc}).err;
}

inline void free_all(allocator a, std::source_location loc = std::source_location::current()) noexcept {
    detail::check(try_free_all(a, loc), loc);
}

inline alloc_result try_resize_bytes(
    void *ptr,
    usize old_size,
    usize new_size,
    usize alignment,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    return detail::call(a, {alloc_mode::resize, flags, new_size, alignment, ptr, old_size, loc});
}

[[nodiscard]] inline void *resize_bytes(
    void *ptr,
    usize old_size,
    usize new_size,
    usize alignment,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    const alloc_result r = try_resize_bytes(ptr, old_size, new_size, alignment, a, flags, loc);
    detail::check(r.err, loc);
    return r.ptr;
}

// True if the block now has new_size bytes at the same address. Not fitting (out_of_memory) and
// an allocator without the mode (mode_unsupported) are expected and return false.
// Any other error is a bug. ptr must not be null and new_size must not be zero.
[[nodiscard]] inline bool try_resize_bytes_in_place(
    void *ptr,
    usize old_size,
    usize new_size,
    usize alignment,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    const alloc_error err =
        detail::call(a, {alloc_mode::resize_in_place, flags, new_size, alignment, ptr, old_size, loc}).err;
    TSTL_ASSERT(
        err == alloc_error::none || err == alloc_error::out_of_memory || err == alloc_error::mode_unsupported,
        "resize_in_place got an invalid pointer or argument");
    return err == alloc_error::none;
}

inline alloc_features query_features(
    allocator a,
    std::source_location loc = std::source_location::current()) noexcept {
    alloc_features features = 0;
    const alloc_request req{alloc_mode::query_features, alloc_flags::none, 0, 1, &features, 0, loc};
    const alloc_error err = detail::call(a, req).err;
    TSTL_ASSERT(err == alloc_error::none, "every allocator must support query_features");
    return features;
}

inline bool supports(
    allocator a,
    alloc_mode mode,
    std::source_location loc = std::source_location::current()) noexcept {
    return has_feature(query_features(a, loc), mode);
}

// TYPES HELPERS
namespace detail {

template <class T>
concept raw_allocatable = std::is_trivially_copyable_v<T> && std::is_same_v<T, std::remove_cv_t<T>>;

// count * sizeof(T) into out, or false if it overflows.
template <class T>
constexpr bool bytes_for(usize count, usize &out) noexcept {
    if (count > std::numeric_limits<usize>::max() / sizeof(T)) {
        return false;
    }
    out = count * sizeof(T);
    return true;
}

} // namespace detail

// Typed version of alloc_result. On error, items is empty.
template <class T>
struct [[nodiscard]] alloc_view_result {
    view<T> items;
    alloc_error err;
};

template <detail::raw_allocatable T>
alloc_view_result<T> try_alloc(
    usize count,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    usize size = 0;
    if (!detail::bytes_for<T>(count, size)) {
        return {{}, alloc_error::invalid_argument};
    }
    const alloc_result r = try_alloc_bytes(size, alignof(T), a, flags, loc);
    if (r.err != alloc_error::none) {
        return {{}, r.err};
    }
    return {{static_cast<T *>(r.ptr), count}, alloc_error::none};
}

template <detail::raw_allocatable T>
[[nodiscard]] view<T> alloc(
    usize count,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    const alloc_view_result<T> r = try_alloc<T>(count, a, flags, loc);
    detail::check(r.err, loc);
    return r.items;
}

template <detail::raw_allocatable T>
[[nodiscard]] alloc_error try_free(
    view<T> items,
    allocator a,
    std::source_location loc = std::source_location::current()) noexcept {
    return try_free_bytes(items.ptr, items.len * sizeof(T), alignof(T), a, loc);
}

template <detail::raw_allocatable T>
void free(view<T> items, allocator a, std::source_location loc = std::source_location::current()) noexcept {
    detail::check(try_free(items, a, loc), loc);
}

template <detail::raw_allocatable T>
alloc_view_result<T> try_resize(
    view<T> items,
    usize new_count,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    usize size = 0;
    if (!detail::bytes_for<T>(new_count, size)) {
        return {{}, alloc_error::invalid_argument};
    }
    const alloc_result r = try_resize_bytes(items.ptr, items.len * sizeof(T), size, alignof(T), a, flags, loc);
    if (r.err != alloc_error::none) {
        return {{}, r.err};
    }
    return {{static_cast<T *>(r.ptr), new_count}, alloc_error::none};
}

template <detail::raw_allocatable T>
[[nodiscard]] view<T> resize(
    view<T> items,
    usize new_count,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    const alloc_view_result<T> r = try_resize(items, new_count, a, flags, loc);
    detail::check(r.err, loc);
    return r.items;
}

// On success items.len becomes new_count and on failure items is unchanged.
// items must not be empty and new_count must not be zero.
template <detail::raw_allocatable T>
[[nodiscard]] bool try_resize_in_place(
    view<T> &items,
    usize new_count,
    allocator a,
    alloc_flags flags = alloc_flags::none,
    std::source_location loc = std::source_location::current()) noexcept {
    usize size = 0;
    if (!detail::bytes_for<T>(new_count, size)) {
        return false;
    }
    if (!try_resize_bytes_in_place(items.ptr, items.len * sizeof(T), size, alignof(T), a, flags, loc)) {
        return false;
    }
    items.len = new_count;
    return true;
}

} // namespace tstl
