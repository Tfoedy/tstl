/**
 * @file fixed_buffer.hpp
 * @brief This is meant to be the simplest allocator implementation, to test the gist of the design.
 *
 */
#pragma once
#include "allocator.hpp"
#include "assert.hpp"
#include "types.hpp"

namespace tstl {

class fixed_buffer {
    // start of the memory
    byte *m_buffer;
    // size in bytes
    usize m_capacity;
    // used so far
    usize m_offset = 0;

public:
    fixed_buffer(byte *buffer, usize capacity) noexcept : m_buffer(buffer), m_capacity(capacity) {
        TSTL_ASSERT(buffer != nullptr || capacity == 0);
    }

    fixed_buffer(const fixed_buffer &) = delete;
    fixed_buffer &operator=(const fixed_buffer &) = delete;

    allocator to_allocator() noexcept { return {&procedure, this}; }

private:
    static alloc_result procedure(void *data, const alloc_request &req) noexcept {
        auto *self = static_cast<fixed_buffer *>(data);

        switch (req.mode) {
            case alloc_mode::alloc:
            {
                if (req.size == 0) {
                    return {nullptr, alloc_error::none};
                }
                if (req.size > self->m_capacity - self->m_offset) {
                    return {nullptr, alloc_error::out_of_memory};
                }

                byte *ptr = self->m_buffer + self->m_offset;
                self->m_offset += req.size;
                return {ptr, alloc_error::none};
            }

            case alloc_mode::free:
            case alloc_mode::free_all:
            case alloc_mode::resize:
            case alloc_mode::resize_in_place:
            case alloc_mode::query_features:
                return {nullptr, alloc_error::mode_unsupported};
        }
        TSTL_UNREACHABLE();
    }
};

} // namespace tstl
