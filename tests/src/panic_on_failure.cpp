#include <tstl/allocator.hpp>
#include <tstl/fixed_buffer.hpp>
#include <tstl/mem.hpp>
#include <tstl/panic_on_failure.hpp>

#include "crash.hpp"
#include "doctest.h"

#include <string>

using namespace tstl;

namespace {

constexpr byte kept{0xAA};
constexpr auto ok = alloc_error::none;
constexpr auto oom = alloc_error::out_of_memory;

struct pn_test {
    alignas(64) byte buf[256];
    fixed_buffer fb{buf, sizeof buf};
    panic_on_failure panicking{fb.to_allocator()};
    allocator a = panicking.to_allocator();
};

alloc_result query_only(void *, const alloc_request &req) noexcept {
    if (req.mode != alloc_mode::query_features) {
        return {nullptr, alloc_error::mode_unsupported};
    }
    *static_cast<alloc_features *>(req.old_ptr) = feature_bit(alloc_mode::query_features);
    return {nullptr, ok};
}

bool filled(const void *p, usize n, byte value) {
    for (usize i = 0; i < n; ++i) {
        if (static_cast<const byte *>(p)[i] != value) {
            return false;
        }
    }
    return true;
}

} // namespace

TEST_CASE("successful requests pass through unchanged") {
    pn_test t;
    void *p = alloc_bytes(16, 1, t.a);
    CHECK(p == t.buf);

    void *q = resize_bytes(p, 16, 64, 1, t.a);
    CHECK(q == t.buf);
    CHECK(try_resize_bytes_in_place(q, 64, 32, 1, t.a));

    const alloc_result empty = try_alloc_bytes(0, 1, t.a);
    CHECK(empty.err == ok);
    CHECK(empty.ptr == nullptr);

    CHECK(try_free_bytes(q, 32, 1, t.a) == ok);
    CHECK(try_free_all(t.a) == ok);
    CHECK(query_features(t.a) == query_features(t.fb.to_allocator()));
}

TEST_CASE("resize_in_place that does not fit is passed back") {
    pn_test t;
    void *older = alloc_bytes(32, 1, t.a);
    set_bytes(older, kept, 32);
    (void)alloc_bytes(32, 1, t.a);

    CHECK_FALSE(try_resize_bytes_in_place(older, 32, 64, 1, t.a));
    CHECK(filled(older, 32, kept));
}

TEST_CASE("resize_in_place the parent does not support is passed back") {
    panic_on_failure panicking{{&query_only, nullptr}};
    byte block[16];
    CHECK_FALSE(try_resize_bytes_in_place(block, 16, 32, 1, panicking.to_allocator()));
}

#if TSTL_OS_POSIX
TEST_CASE("a failed request panics with the error and the caller's line") {
    const int line = __LINE__ + 3;
    const std::string out = stderr_of_abort([] {
        pn_test t;
        (void)try_alloc_bytes(1024, 1, t.a);
    });
    CHECK(out.find("allocation failed: out_of_memory") != std::string::npos);
    CHECK(out.find("panic_on_failure.cpp:" + std::to_string(line)) != std::string::npos);
}

TEST_CASE("every kind of failure panics outside resize_in_place's expected ones") {
    const std::string bad_align = stderr_of_abort([] {
        pn_test t;
        (void)try_alloc_bytes(8, 3, t.a);
    });
    CHECK(bad_align.find("allocation failed: invalid_argument") != std::string::npos);

    const std::string bad_free = stderr_of_abort([] {
        pn_test t;
        byte other[16];
        (void)try_free_bytes(other, 16, 1, t.a);
    });
    CHECK(bad_free.find("allocation failed: invalid_pointer") != std::string::npos);

    const std::string grow = stderr_of_abort([] {
        pn_test t;
        void *p = alloc_bytes(16, 1, t.a);
        (void)try_resize_bytes(p, 16, 1024, 1, t.a);
    });
    CHECK(grow.find("allocation failed: out_of_memory") != std::string::npos);

    const std::string unsupported = stderr_of_abort([] {
        panic_on_failure panicking{{&query_only, nullptr}};
        (void)try_alloc_bytes(16, 1, panicking.to_allocator());
    });
    CHECK(unsupported.find("allocation failed: mode_unsupported") != std::string::npos);

    const std::string in_place_null = stderr_of_abort([] {
        pn_test t;
        const alloc_request
            req{alloc_mode::resize_in_place, alloc_flags::none, 16, 1, nullptr, 0, std::source_location::current()};
        (void)t.a.procedure(t.a.data, req);
    });
    CHECK(in_place_null.find("allocation failed: invalid_argument") != std::string::npos);
}
#endif
