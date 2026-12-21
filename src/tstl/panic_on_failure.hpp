/**
 * @file panic_on_failure.hpp
 * @brief Wrapper that passes every request to a parent allocator and panics when one fails.
 */

#pragma once
#include "tstl/allocator.hpp"
#include "tstl/assert.hpp"

namespace tstl {

class panic_on_failure {
    allocator m_parent;

public:
    explicit panic_on_failure(allocator parent) noexcept : m_parent(parent) {
        TSTL_ASSERT(parent.procedure != nullptr, "allocator has no procedure");
    }

    panic_on_failure(const panic_on_failure &) = delete;
    panic_on_failure &operator=(const panic_on_failure &) = delete;

    allocator to_allocator() noexcept { return {&procedure, this}; }

private:
    static alloc_result procedure(void *data, const alloc_request &req) noexcept {
        auto *self = static_cast<panic_on_failure *>(data);

        const alloc_result r = self->m_parent.procedure(self->m_parent.data, req);
        if (r.err != alloc_error::none && !is_expected(req.mode, r.err)) [[unlikely]] {
            detail::alloc_failed(r.err, req.loc);
        }
        return r;
    }

    static bool is_expected(alloc_mode mode, alloc_error err) noexcept {
        return mode == alloc_mode::resize_in_place
            && (err == alloc_error::out_of_memory || err == alloc_error::mode_unsupported);
    }
};

} // namespace tstl
