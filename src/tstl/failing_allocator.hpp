/**
 * @file failing_allocator.hpp
 * @brief Wrapper that passes requests to a parent allocator until a set number, then fails them with out_of_memory.
 */

#pragma once
#include "tstl/allocator.hpp"
#include "tstl/assert.hpp"
#include "tstl/types.hpp"

#include <limits>

namespace tstl {

class failing_allocator {
    allocator m_parent;
    usize m_fail_after;
    usize m_requests = 0;
    usize m_injected = 0;

public:
    static constexpr usize never = std::numeric_limits<usize>::max();

    explicit failing_allocator(allocator parent, usize fail_after = never) noexcept
        : m_parent(parent), m_fail_after(fail_after) {
        TSTL_ASSERT(parent.procedure != nullptr, "allocator has no procedure");
    }

    failing_allocator(const failing_allocator &) = delete;
    failing_allocator &operator=(const failing_allocator &) = delete;

    allocator to_allocator() noexcept { return {&procedure, this}; }

    // Fallible requests seen, failed ones included.
    usize requests() const noexcept { return m_requests; }

    // Requests failed by this wrapper, not by the parent.
    usize injected() const noexcept { return m_injected; }

private:
    static alloc_result procedure(void *data, const alloc_request &req) noexcept {
        auto *self = static_cast<failing_allocator *>(data);

        if (is_fallible(req) && self->m_requests++ >= self->m_fail_after) {
            ++self->m_injected;
            return {nullptr, alloc_error::out_of_memory};
        }
        return self->m_parent.procedure(self->m_parent.data, req);
    }

    static bool is_fallible(const alloc_request &req) noexcept {
        switch (req.mode) {
            case alloc_mode::alloc:
            case alloc_mode::resize:
            case alloc_mode::resize_in_place:
                return req.size != 0;
            case alloc_mode::free:
            case alloc_mode::free_all:
            case alloc_mode::query_features:
                return false;
        }
        return false;
    }
};

} // namespace tstl
