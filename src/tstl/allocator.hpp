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

// everything a procedure needs to know about a request
struct alloc_request {
    alloc_mode mode;          // what to do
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
