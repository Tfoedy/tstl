/**
 * @file allocator.hpp
 * @brief The allocator interface.
 *
 *
 * An allocator is a value of two pointers, a procedure and the instance it acts on. One
 * procedure serves every request through alloc_mode.
 */

#pragma once
#include "tstl/types.hpp"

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
    alloc_mode mode;
    alloc_flags flags;
    usize size;
    usize alignment;
    void *old_ptr;
    usize old_size;
    std::source_location loc;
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
