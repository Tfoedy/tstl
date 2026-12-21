/**
 * @file fixed_buffer.hpp
 * @brief Bump allocator over a provided buffer. This is the reference implementation of the allocator contract.
 *
 * Hands out consecutive blocks by moving a cursor forward. Only the most recent block can be freed, grown or shrunk in
 * place. Freeing an older block succeeds as a no operation, and resize copies a growing older block to a new one, while
 * the old space stays used until free_all.
 *
 * Allocation goes through to_allocator(). The public members are only what the allocator interface cannot express.
 *
 * Bytes a block gives up (free, a shrink, free_all, the old block of a resize that moves) are filled with 0xDD when
 * TSTL_MEMORY_DEBUG is on. Under ASan every byte outside a live block is poisoned, and the destructor unpoisons the
 * whole buffer before it goes back to its owner.
 */

#pragma once
#include "tstl/allocator.hpp"
#include "tstl/assert.hpp"
#include "tstl/bit.hpp"
#include "tstl/mem.hpp"
#include "tstl/platform.hpp"
#include "tstl/types.hpp"

namespace tstl {

class fixed_buffer {
    byte *m_buffer;
    usize m_capacity;
    usize m_offset = 0;

public:
    fixed_buffer(byte *buffer, usize capacity) noexcept : m_buffer(buffer), m_capacity(capacity) {
        TSTL_ASSERT(buffer != nullptr || capacity == 0);
        TSTL_ASAN_POISON(m_buffer, m_capacity);
    }

    ~fixed_buffer() noexcept { TSTL_ASAN_UNPOISON(m_buffer, m_capacity); }

    fixed_buffer(const fixed_buffer &) = delete;
    fixed_buffer &operator=(const fixed_buffer &) = delete;

    allocator to_allocator() noexcept { return {&procedure, this}; }

    usize capacity() const noexcept { return m_capacity; }
    usize used() const noexcept { return m_offset; }
    usize remaining() const noexcept { return m_capacity - m_offset; }

private:
    static constexpr byte dead_byte{0xDD};

    alloc_result alloc(usize size, usize alignment, alloc_flags flags = alloc_flags::none) noexcept {
        if (size == 0) {
            return {nullptr, alloc_error::none};
        }
        if (!is_pow2(alignment)) {
            return {nullptr, alloc_error::invalid_argument};
        }

        const usize padding = align_padding(m_buffer + m_offset, alignment);
        const usize left = m_capacity - m_offset;
        if (padding > left || size > left - padding) {
            return {nullptr, alloc_error::out_of_memory};
        }

        byte *ptr = m_buffer + m_offset + padding;
        m_offset += padding + size;
        TSTL_ASAN_UNPOISON(ptr, size);
        if (!has_flag(flags, alloc_flags::non_zeroed)) {
            zero_bytes(ptr, size);
        }
        return {ptr, alloc_error::none};
    }

    [[nodiscard]] alloc_error free(void *ptr, usize size, usize alignment) noexcept {
        if (ptr == nullptr) {
            return alloc_error::none;
        }
        if (const alloc_error err = check_block(ptr, size, alignment); err != alloc_error::none) {
            return err;
        }

        auto *block = static_cast<byte *>(ptr);
        if (is_last(block, size)) {
            m_offset = offset_of(block);
        }
        retire(block, size);
        return alloc_error::none;
    }

    void free_all() noexcept {
        retire(m_buffer, m_offset);
        m_offset = 0;
    }

    alloc_result resize(
        void *ptr,
        usize old_size,
        usize new_size,
        usize alignment,
        alloc_flags flags = alloc_flags::none) noexcept {
        if (ptr == nullptr) {
            return alloc(new_size, alignment, flags);
        }
        if (new_size == 0) {
            return {nullptr, free(ptr, old_size, alignment)};
        }
        return resize_block(static_cast<byte *>(ptr), old_size, new_size, alignment, flags, true);
    }

    alloc_result resize_in_place(
        void *ptr,
        usize old_size,
        usize new_size,
        usize alignment,
        alloc_flags flags = alloc_flags::none) noexcept {
        if (ptr == nullptr || new_size == 0) {
            return {nullptr, alloc_error::invalid_argument};
        }
        return resize_block(static_cast<byte *>(ptr), old_size, new_size, alignment, flags, false);
    }

    static alloc_result procedure(void *data, const alloc_request &req) noexcept {
        auto *self = static_cast<fixed_buffer *>(data);

        switch (req.mode) {
            case alloc_mode::alloc:
                return self->alloc(req.size, req.alignment, req.flags);
            case alloc_mode::free:
                return {nullptr, self->free(req.old_ptr, req.old_size, req.alignment)};
            case alloc_mode::free_all:
                self->free_all();
                return {nullptr, alloc_error::none};
            case alloc_mode::resize:
                return self->resize(req.old_ptr, req.old_size, req.size, req.alignment, req.flags);
            case alloc_mode::resize_in_place:
                return self->resize_in_place(req.old_ptr, req.old_size, req.size, req.alignment, req.flags);
            case alloc_mode::query_features:
                return query(req);
        }
        return {nullptr, alloc_error::mode_unsupported};
    }

    usize offset_of(const void *ptr) const noexcept {
        return reinterpret_cast<uptr>(ptr) - reinterpret_cast<uptr>(m_buffer);
    }

    bool owns(const void *ptr, usize size) const noexcept {
        const uptr start = reinterpret_cast<uptr>(m_buffer);
        const uptr address = reinterpret_cast<uptr>(ptr);
        if (address < start || address - start > m_offset) {
            return false;
        }
        return size <= m_offset - (address - start);
    }

    bool is_last(const void *ptr, usize size) const noexcept { return offset_of(ptr) + size == m_offset; }

    alloc_error check_block(const void *ptr, usize size, usize alignment) const noexcept {
        if (!is_pow2(alignment)) {
            return alloc_error::invalid_argument;
        }
        if (!owns(ptr, size) || !is_aligned(ptr, alignment)) {
            return alloc_error::invalid_pointer;
        }
        return alloc_error::none;
    }

    // Marks bytes that no live block uses any more: debug fill, then ASan poison.
    static void retire(byte *ptr, usize size) noexcept {
#if TSTL_MEMORY_DEBUG
        TSTL_ASAN_UNPOISON(ptr, size);
        set_bytes(ptr, dead_byte, size);
#endif
        TSTL_ASAN_POISON(ptr, size);
    }

    alloc_result resize_block(
        byte *ptr,
        usize old_size,
        usize new_size,
        usize alignment,
        alloc_flags flags,
        bool may_move) noexcept {
        if (const alloc_error err = check_block(ptr, old_size, alignment); err != alloc_error::none) {
            return {nullptr, err};
        }

        const bool last = is_last(ptr, old_size);

        if (new_size <= old_size) {
            if (last) {
                m_offset = offset_of(ptr) + new_size;
            }
            retire(ptr + new_size, old_size - new_size);
            return {ptr, alloc_error::none};
        }

        const usize extra = new_size - old_size;
        const bool zero = !has_flag(flags, alloc_flags::non_zeroed);
        if (last) {
            if (extra > m_capacity - m_offset) {
                return {nullptr, alloc_error::out_of_memory};
            }
            m_offset += extra;
            TSTL_ASAN_UNPOISON(ptr + old_size, extra);
            if (zero) {
                zero_bytes(ptr + old_size, extra);
            }
            return {ptr, alloc_error::none};
        }

        if (!may_move) {
            return {nullptr, alloc_error::out_of_memory};
        }

        const alloc_result moved = alloc(new_size, alignment, alloc_flags::non_zeroed);
        if (moved.err != alloc_error::none) {
            return moved;
        }
        auto *new_ptr = static_cast<byte *>(moved.ptr);
        copy_bytes(new_ptr, ptr, old_size);
        if (zero) {
            zero_bytes(new_ptr + old_size, extra);
        }
        retire(ptr, old_size);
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
