/**
 * @file failing_allocator.hpp
 * @brief Wrapper that passes requests to a parent allocator until a set number, then fails them with out_of_memory.
 * For testing
 */

#pragma once
#include "tstl/allocator.hpp"
#include "tstl/types.hpp"

#include <limits>

namespace tstl {

class failing_allocator {
    allocator m_parent;
    usize m_fail_after;
    usize m_requests = 0;

public:
    static constexpr usize never = std::numeric_limits<usize>::max();

    explicit failing_allocator(allocator parent, usize fail_after = never) noexcept
        : m_parent(parent), m_fail_after(fail_after) {}

    failing_allocator(const failing_allocator &) = delete;
    failing_allocator &operator=(const failing_allocator &) = delete;

    allocator to_allocator() noexcept { return {&procedure, this}; }

    // Fallible requests seen, failed ones included
    usize requests() const noexcept { return m_requests; }

    // Requests failed by this wrapper, not by the parent
    usize injected() const noexcept { return m_requests > m_fail_after ? m_requests - m_fail_after : 0; }

private:
    static alloc_result procedure(void *data, const alloc_request &req) noexcept {
        auto &self = *static_cast<failing_allocator *>(data);
        const bool fallible =
            req.mode == alloc_mode::alloc || req.mode == alloc_mode::resize || req.mode == alloc_mode::resize_in_place;

        if (fallible && self.m_requests++ >= self.m_fail_after) {
            return {nullptr, alloc_error::out_of_memory};
        }
        return request(self.m_parent, req);
    }
};

} // namespace tstl
