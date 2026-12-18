/**
 * @file allocator.hpp
 *
 */

#pragma once
#include "types.hpp"
#include <source_location>
#include <type_traits>

namespace tstl {

enum class alloc_error : u8 {
    none, // no error, success
    out_of_memory,
    mode_unsupported,
    invalid_pointer, // the pointer is not from this allocator
    invalid_argument // bad size or alignment
};

enum class alloc_mode : u8 {
    alloc,           // new block
    free,            // release one block
    free_all,        // release every block altogether
    resize,          // change block's size, move if neede
    resize_in_place, // change block's size, in place or faile
    query_features   // raport which of these is support by the allocator
};

enum class alloc_flags : u8 {
    none = 0,
    non_zeroed = 1 << 0 // leave new memory uninitialized
};

constexpr bool has_flag(alloc_flags flags, alloc_flags flag) noexcept {
    return (static_cast<u8>(flags) & static_cast<u8>(flag)) != 0;
}

// one bit per alloc_mode, written by query_features to the address in old_ptr
using alloc_features = u32;

constexpr alloc_features feature_bit(alloc_mode mode) noexcept {
    return alloc_features{1} << static_cast<u32>(mode);
}

constexpr bool has_feature(alloc_features features, alloc_mode mode) noexcept {
    return (features & feature_bit(mode)) != 0;
}

// everything a procedure needs to know about a request
struct alloc_request {
    alloc_mode mode;          // what to do
    alloc_flags flags;        // how to do it
    usize size;               // size wanted (or new size or resize)
    usize alignment;          // alignment wanted
    void *old_ptr;            // the existing block
    usize old_size;           // the current size of the block
    std::source_location loc; // who asked
};

struct [[nodiscard]] alloc_result {
    void *ptr;
    alloc_error err;
};

using alloc_procedure = alloc_result (*)(void *data, const alloc_request &req) noexcept;

struct allocator {
    alloc_procedure procedure;
    void *data;

    friend bool operator==(const allocator &, const allocator &) = default;
};

static_assert(sizeof(allocator) == 16);
static_assert(std::is_trivially_copyable_v<allocator>);

} // namespace tstl
