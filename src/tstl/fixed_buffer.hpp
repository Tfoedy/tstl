/**
 * @file fixed_buffer.hpp
 * @brief Bump allocator over a provided buffer. This is the reference implementation of the allocator contract.
 *
 * Hands out consecutive blocks by moving a cursor forward. Only the most recent block can be freed, grown or shrunk in
 * place. Freeing an older block succeeds as a no operation, and resize copies a growing older block to a new one, while
 * the old space stays used until free_all.
 *
 * Bytes a block gives up (free, a shrink, free_all, the old block of a resize that moves) are filled with 0xDD when
 * TSTL_DEBUG is on.
 */

#pragma once
#include "tstl/allocator.hpp"
#include "tstl/bit.hpp"
#include "tstl/mem.hpp"
#include "tstl/platform.hpp"
#include "tstl/types.hpp"
#include "tstl/view.hpp"

namespace tstl {

class fixed_buffer {
    byte *m_buffer;
    usize m_capacity;
    usize m_offset = 0;

public:
    explicit fixed_buffer(view<byte> buffer) noexcept : m_buffer(buffer.ptr), m_capacity(buffer.len) {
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
    static alloc_result procedure(void *data, const alloc_request &req) noexcept {
        auto &self = *static_cast<fixed_buffer *>(data);
        switch (req.mode) {
            case alloc_mode::alloc:
                return self.alloc(req);
            case alloc_mode::free:
                return self.free(req);
            case alloc_mode::free_all:
                retire(self.m_buffer, self.m_offset);
                self.m_offset = 0;
                return {};
            case alloc_mode::resize:
            case alloc_mode::resize_in_place:
                return self.resize(req);
            case alloc_mode::root:
                return {data, alloc_error::none};
        }
        return {nullptr, alloc_error::mode_unsupported};
    }

    alloc_result alloc(const alloc_request &req) noexcept {
        const usize padding = align_padding(m_buffer + m_offset, req.alignment);
        if (padding > remaining() || req.size > remaining() - padding) {
            return {nullptr, alloc_error::out_of_memory};
        }
        m_offset += padding;
        return {take(req.size, req.init), alloc_error::none};
    }

    alloc_result free(const alloc_request &req) noexcept {
        TSTL_ASSERT_AT(req.loc, owns(req), "not a live block of this fixed_buffer");
        if (is_last(req)) {
            m_offset -= req.old_size;
        }
        retire(static_cast<byte *>(req.old_ptr), req.old_size);
        return {};
    }

    alloc_result resize(const alloc_request &req) noexcept {
        TSTL_ASSERT_AT(req.loc, owns(req), "not a live block of this fixed_buffer");
        auto *block = static_cast<byte *>(req.old_ptr);

        if (req.size <= req.old_size) {
            const usize extra = req.old_size - req.size;
            if (is_last(req)) {
                m_offset -= extra;
            }
            retire(block + req.size, extra);
            return {block, alloc_error::none};
        }
        if (is_last(req)) {
            const usize extra = req.size - req.old_size;
            if (extra > remaining()) {
                return {nullptr, alloc_error::out_of_memory};
            }
            take(extra, req.init);
            return {block, alloc_error::none};
        }
        if (req.mode == alloc_mode::resize_in_place) {
            return {nullptr, alloc_error::out_of_memory};
        }
        return detail::resize_by_moving(to_allocator(), req);
    }

    byte *take(usize size, alloc_init init) noexcept {
        byte *ptr = m_buffer + m_offset;
        m_offset += size;
        TSTL_ASAN_UNPOISON(ptr, size);
        if (init == alloc_init::zeroed) {
            zero_bytes(ptr, size);
        }
        return ptr;
    }

    static void retire(byte *ptr, usize size) noexcept {
#if TSTL_DEBUG
        TSTL_ASAN_UNPOISON(ptr, size);
        set_bytes(ptr, byte{0xDD}, size);
#endif
        TSTL_ASAN_POISON(ptr, size);
    }

    usize offset_of(const void *ptr) const noexcept {
        return reinterpret_cast<uptr>(ptr) - reinterpret_cast<uptr>(m_buffer);
    }

    bool owns(const alloc_request &req) const noexcept {
        const usize offset = offset_of(req.old_ptr);
        return offset <= m_offset && req.old_size <= m_offset - offset && is_aligned(req.old_ptr, req.alignment);
    }

    bool is_last(const alloc_request &req) const noexcept { return offset_of(req.old_ptr) + req.old_size == m_offset; }
};

} // namespace tstl
