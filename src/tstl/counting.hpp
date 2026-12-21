/**
 * @file counting.hpp
 * @brief Wrapper that passes every request to a parent allocator and counts what its callers ask for.
 *
 */

#pragma once
#include "tstl/allocator.hpp"
#include "tstl/assert.hpp"
#include "tstl/types.hpp"

namespace tstl {

struct alloc_counts {
    usize allocs = 0;
    usize frees = 0;
    usize resizes = 0;
    usize failures = 0;
    usize live_bytes = 0;
    usize peak_bytes = 0;
};

class counting_allocator {
    allocator m_parent;
    alloc_counts m_counts;

public:
    explicit counting_allocator(allocator parent) noexcept : m_parent(parent) {
        TSTL_ASSERT(parent.procedure != nullptr, "allocator has no procedure");
    }

    counting_allocator(const counting_allocator &) = delete;
    counting_allocator &operator=(const counting_allocator &) = delete;

    allocator to_allocator() noexcept { return {&procedure, this}; }

    const alloc_counts &counts() const noexcept { return m_counts; }

    void reset() noexcept { m_counts = {}; }

private:
    static alloc_result procedure(void *data, const alloc_request &req) noexcept {
        auto *self = static_cast<counting_allocator *>(data);

        const alloc_result r = self->m_parent.procedure(self->m_parent.data, req);
        if (r.err != alloc_error::none) {
            ++self->m_counts.failures;
            return r;
        }
        self->count(req);
        return r;
    }

    void count(const alloc_request &req) noexcept {
        switch (req.mode) {
            case alloc_mode::alloc:
                if (req.size != 0) {
                    ++m_counts.allocs;
                    add(req.size);
                }
                return;
            case alloc_mode::free:
                if (req.old_ptr != nullptr) {
                    ++m_counts.frees;
                    m_counts.live_bytes -= req.old_size;
                }
                return;
            case alloc_mode::free_all:
                m_counts.live_bytes = 0;
                return;
            case alloc_mode::resize:
            case alloc_mode::resize_in_place:
            {
                const usize old_size = req.old_ptr != nullptr ? req.old_size : 0;
                if (old_size == 0 && req.size == 0) {
                    return;
                }
                ++m_counts.resizes;
                if (req.size >= old_size) {
                    add(req.size - old_size);
                } else {
                    m_counts.live_bytes -= old_size - req.size;
                }
                return;
            }
            case alloc_mode::query_features:
                return;
        }
        TSTL_UNREACHABLE();
    }

    void add(usize bytes) noexcept {
        m_counts.live_bytes += bytes;
        if (m_counts.live_bytes > m_counts.peak_bytes) {
            m_counts.peak_bytes = m_counts.live_bytes;
        }
    }
};

} // namespace tstl
