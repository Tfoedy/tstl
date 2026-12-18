/**
 * @file fixed_buffer.hpp
 * @brief Bump allocator over a caller-provided buffer; the reference implementation of the allocator contract.
 *
 * Hands out consecutive blocks from a fixed buffer by moving a cursor forward. Only the most recent
 * block can be freed, grown or shrunk in place; older blocks stay used until free_all.
 */
#pragma once
#include "allocator.hpp"
#include "assert.hpp"
#include "bit.hpp"
#include "mem.hpp"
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
                return self->allocate(req.size, req.alignment, !has_flag(req.flags, alloc_flags::non_zeroed));
            case alloc_mode::free:
                return self->deallocate(req);
            case alloc_mode::free_all:
                self->m_offset = 0;
                return {nullptr, alloc_error::none};
            case alloc_mode::resize:
                return self->resize(req, true);
            case alloc_mode::resize_in_place:
                return self->resize(req, false);
            case alloc_mode::query_features:
                return query(req);
        }
        TSTL_UNREACHABLE();
    }

    // offset of a pointer already known to be inside the buffer
    usize offset_of(const void *ptr) const noexcept {
        return reinterpret_cast<uptr>(ptr) - reinterpret_cast<uptr>(m_buffer);
    }

    // the block [ptr, ptr + size) lies inside the used part of the buffer
    bool owns(const void *ptr, usize size) const noexcept {
        const uptr start = reinterpret_cast<uptr>(m_buffer);
        const uptr address = reinterpret_cast<uptr>(ptr);
        if (address < start || address - start > m_offset) {
            return false;
        }
        return size <= m_offset - (address - start);
    }

    // the block ends exactly at the cursor, so it can grow, shrink or be freed for real
    bool is_last(const void *ptr, usize size) const noexcept { return offset_of(ptr) + size == m_offset; }

    // checks shared by every mode that receives an existing block
    alloc_error check_block(const alloc_request &req) const noexcept {
        if (!is_pow2(req.alignment)) {
            return alloc_error::invalid_argument;
        }
        if (!owns(req.old_ptr, req.old_size) || !is_aligned(req.old_ptr, req.alignment)) {
            return alloc_error::invalid_pointer;
        }
        return alloc_error::none;
    }

    alloc_result allocate(usize size, usize alignment, bool zero) noexcept {
        if (size == 0) {
            return {nullptr, alloc_error::none};
        }
        if (!is_pow2(alignment)) {
            return {nullptr, alloc_error::invalid_argument};
        }

        const usize padding = align_padding(m_buffer + m_offset, alignment);

        const usize remaining = m_capacity - m_offset;
        if (padding > remaining || size > remaining - padding) {
            return {nullptr, alloc_error::out_of_memory};
        }

        byte *ptr = m_buffer + m_offset + padding;
        m_offset += padding + size;
        if (zero) {
            zero_bytes(ptr, size);
        }
        return {ptr, alloc_error::none};
    }

    alloc_result deallocate(const alloc_request &req) noexcept {
        if (req.old_ptr == nullptr) {
            return {nullptr, alloc_error::none};
        }
        if (const alloc_error err = check_block(req); err != alloc_error::none) {
            return {nullptr, err};
        }

        if (is_last(req.old_ptr, req.old_size)) {
            m_offset = offset_of(req.old_ptr);
        }
        return {nullptr, alloc_error::none};
    }

    alloc_result resize(const alloc_request &req, bool may_move) noexcept {
        const bool zero = !has_flag(req.flags, alloc_flags::non_zeroed);

        if (!may_move && (req.old_ptr == nullptr || req.size == 0)) {
            return {nullptr, alloc_error::invalid_argument};
        }
        if (req.old_ptr == nullptr) {
            return allocate(req.size, req.alignment, zero);
        }
        if (req.size == 0) {
            return deallocate(req);
        }
        if (const alloc_error err = check_block(req); err != alloc_error::none) {
            return {nullptr, err};
        }

        auto *old_ptr = static_cast<byte *>(req.old_ptr);
        const usize offset = offset_of(old_ptr);
        const bool last = is_last(old_ptr, req.old_size);

        if (req.size <= req.old_size) {
            if (last) {
                m_offset = offset + req.size;
            }
            return {old_ptr, alloc_error::none};
        }

        const usize extra = req.size - req.old_size;
        if (last) {
            if (extra > m_capacity - m_offset) {
                return {nullptr, alloc_error::out_of_memory};
            }
            m_offset += extra;
            if (zero) {
                zero_bytes(old_ptr + req.old_size, extra);
            }
            return {old_ptr, alloc_error::none};
        }

        if (!may_move) {
            return {nullptr, alloc_error::out_of_memory};
        }

        const alloc_result moved = allocate(req.size, req.alignment, false);
        if (moved.err != alloc_error::none) {
            return moved;
        }
        auto *new_ptr = static_cast<byte *>(moved.ptr);
        copy_bytes(new_ptr, old_ptr, req.old_size);
        if (zero) {
            zero_bytes(new_ptr + req.old_size, extra);
        }
        return {new_ptr, alloc_error::none};
    }

    static alloc_result query(const alloc_request &req) noexcept {
        if (req.old_ptr == nullptr) {
            return {nullptr, alloc_error::invalid_argument};
        }
        *static_cast<alloc_features *>(req.old_ptr) = feature_bit(alloc_mode::alloc)
                                                    | feature_bit(alloc_mode::free)
                                                    | feature_bit(alloc_mode::free_all)
                                                    | feature_bit(alloc_mode::resize)
                                                    | feature_bit(alloc_mode::resize_in_place)
                                                    | feature_bit(alloc_mode::query_features);
        return {nullptr, alloc_error::none};
    }
};

} // namespace tstl
