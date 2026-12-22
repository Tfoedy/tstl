/**
 * @file allocator.hpp
 * @brief The allocator interface and its contract.
 *
 * An allocator is a value of two pointers: a procedure and the instance it acts on. One procedure serves every request
 * through alloc_mode. Requests are made with request().
 *
 * What a procedure always does:
 * ------------------------
 * - Success is err == none. Every failure returns {nullptr, err} and changes nothing.
 * - It must support every mode except free_all.
 * - New bytes are zeroed when init is zeroed: the whole block in alloc, the bytes past old_size in a resize.
 * - old_ptr, old_size and alignment describe a live block of this allocator: old_size is its latest size, alignment
 *   the one it was allocated with.
 * - It is used from one thread at a time, unless it says otherwise (heap).
 *
 * Modes
 * -----
 * alloc            size, alignment, init
 *     A block of at least size bytes aligned to alignment, or out_of_memory.
 * free             old_ptr, old_size, alignment
 *     Ends the block's lifetime. Not reclaiming the space still counts as success.
 * free_all         nothing
 *     Ends the lifetime of every block.
 * resize           old_ptr, old_size, size, alignment, init
 *     A block of size bytes that keeps the first min(old_size, size) bytes and the alignment, or out_of_memory.
 *     If it moved, the old block is freed.
 * resize_in_place  old_ptr, old_size, size, alignment, init
 *     Like resize, but the block never moves. out_of_memory when it cannot be done where the block is.
 * root             nothing
 *     Returns the identity of the root in ptr: the instance whose reset would destroy the memory. An allocator fed by
 *     the OS, the C allocator or a raw buffer returns its own data. One fed by another allocator passes the request on.
 *
 * What request() answers itself
 * -----------------------------
 * - alloc of 0 and free of null succeed and return null.
 * - resize of null is alloc, resize to 0 is free.
 * - resize_in_place of null or to 0 is out_of_memory: there is no block to keep.
 * - A size above PTRDIFF_MAX is out_of_memory.
 */

#pragma once
#include "tstl/assert.hpp"
#include "tstl/bit.hpp"
#include "tstl/mem.hpp"
#include "tstl/types.hpp"
#include "tstl/utility.hpp"

#include <limits>
#include <type_traits>

namespace tstl {

enum class alloc_error : u8 {
    none,
    out_of_memory,
    mode_unsupported
};

enum class alloc_mode : u8 {
    alloc,
    free,
    free_all,
    resize,
    resize_in_place,
    root
};

enum class alloc_init : u8 {
    zeroed,
    uninitialized
};

struct alloc_request {
    alloc_mode mode = alloc_mode::alloc;
    alloc_init init = alloc_init::zeroed;
    usize size = 0;
    usize alignment = 1;
    void *old_ptr = nullptr;
    usize old_size = 0;
    source_loc loc = source_loc::current();
};

struct [[nodiscard]] alloc_result {
    void *ptr = nullptr;
    alloc_error err = alloc_error::none;
};

struct allocator {
    alloc_result (*procedure)(void *data, const alloc_request &req) noexcept = nullptr;
    void *data = nullptr;
};

static_assert(sizeof(allocator) == 16);
static_assert(std::is_trivially_copyable_v<allocator>);

// Calling a procedure
inline alloc_result request(allocator a, alloc_request req) noexcept {
    TSTL_ASSERT_AT(req.loc, a.procedure != nullptr, "allocator has no procedure");
    TSTL_ASSERT_AT(req.loc, is_pow2(req.alignment), "alignment must be a power of two");

    if (req.mode == alloc_mode::resize && req.old_ptr == nullptr) {
        req.mode = alloc_mode::alloc;
    } else if (req.mode == alloc_mode::resize && req.size == 0) {
        req.mode = alloc_mode::free;
    }

    if (req.mode == alloc_mode::alloc && req.size == 0) {
        return {};
    }
    if (req.mode == alloc_mode::free && req.old_ptr == nullptr) {
        return {};
    }
    if (req.mode == alloc_mode::resize_in_place && (req.old_ptr == nullptr || req.size == 0)) {
        return {nullptr, alloc_error::out_of_memory};
    }
    if (req.size > usize{std::numeric_limits<isize>::max()}) {
        return {nullptr, alloc_error::out_of_memory};
    }
    return a.procedure(a.data, req);
}

// Two allocators with the same root lose their memory together. Only for comparing: heap's root is null.
inline const void *root(allocator a, source_loc loc = source_loc::current()) noexcept {
    return request(a, {.mode = alloc_mode::root, .loc = loc}).ptr;
}

namespace detail {

// The moving half of resize, for procedures: alloc, copy, zero the rest, free.
inline alloc_result resize_by_moving(allocator a, const alloc_request &req) noexcept {
    const alloc_result moved =
        request(a, {.init = alloc_init::uninitialized, .size = req.size, .alignment = req.alignment, .loc = req.loc});
    if (moved.err != alloc_error::none) {
        return moved;
    }
    copy_bytes(moved.ptr, req.old_ptr, min(req.old_size, req.size));
    if (req.size > req.old_size && req.init == alloc_init::zeroed) {
        zero_bytes(static_cast<byte *>(moved.ptr) + req.old_size, req.size - req.old_size);
    }
    (void)request(
        a,
        {.mode = alloc_mode::free,
         .alignment = req.alignment,
         .old_ptr = req.old_ptr,
         .old_size = req.old_size,
         .loc = req.loc});
    return moved;
}

} // namespace detail
} // namespace tstl
