/**
 * @file counting_allocator.hpp
 * @brief Wrapper that passes every request to a parent allocator and counts what its callers ask for.
 */

#pragma once
#include "tstl/allocator.hpp"
#include "tstl/types.hpp"
#include "tstl/utility.hpp"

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
    explicit counting_allocator(allocator parent) noexcept : m_parent(parent) {}

    counting_allocator(const counting_allocator &) = delete;
    counting_allocator &operator=(const counting_allocator &) = delete;

    allocator to_allocator() noexcept { return {&procedure, this}; }

    const alloc_counts &counts() const noexcept { return m_counts; }

private:
    static alloc_result procedure(void *data, const alloc_request &req) noexcept {
        auto &self = *static_cast<counting_allocator *>(data);
        const alloc_result r = request(self.m_parent, req);
        if (r.err == alloc_error::none) {
            self.count(req);
        } else {
            ++self.m_counts.failures;
        }
        return r;
    }

    void count(const alloc_request &req) noexcept {
        alloc_counts &c = m_counts;
        switch (req.mode) {
            case alloc_mode::alloc:
                ++c.allocs;
                c.live_bytes += req.size;
                break;
            case alloc_mode::free:
                ++c.frees;
                c.live_bytes -= req.old_size;
                break;
            case alloc_mode::free_all:
                c.live_bytes = 0;
                break;
            case alloc_mode::resize:
            case alloc_mode::resize_in_place:
                ++c.resizes;
                c.live_bytes = c.live_bytes - req.old_size + req.size;
                break;
            case alloc_mode::root:
                break;
        }
        c.peak_bytes = max(c.peak_bytes, c.live_bytes);
    }
};

} // namespace tstl
