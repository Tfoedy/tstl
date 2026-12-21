#include <tstl/allocator.hpp>
#include <tstl/counting_allocator.hpp>
#include <tstl/failing_allocator.hpp>
#include <tstl/fixed_buffer.hpp>
#include <tstl/mem.hpp>

#include "doctest.h"

using namespace tstl;

namespace {

constexpr byte kept{0xAA};
constexpr auto ok = alloc_error::none;
constexpr auto oom = alloc_error::out_of_memory;

struct fl_test {
    alignas(64) byte buf[256];
    fixed_buffer fb{buf, sizeof buf};
    failing_allocator failing;
    allocator a = failing.to_allocator();

    explicit fl_test(usize fail_after = failing_allocator::never) : failing(fb.to_allocator(), fail_after) {}
};

bool filled(const void *p, usize n, byte value) {
    for (usize i = 0; i < n; ++i) {
        if (static_cast<const byte *>(p)[i] != value) {
            return false;
        }
    }
    return true;
}

bool build(allocator a) {
    const alloc_result first = try_alloc_bytes(16, 1, a);
    if (first.err != ok) {
        return false;
    }
    const alloc_result second = try_alloc_bytes(32, 16, a);
    if (second.err != ok) {
        free_bytes(first.ptr, 16, 1, a);
        return false;
    }
    const alloc_result grown = try_resize_bytes(second.ptr, 32, 96, 16, a);
    if (grown.err != ok) {
        free_bytes(second.ptr, 32, 16, a);
        free_bytes(first.ptr, 16, 1, a);
        return false;
    }
    free_bytes(grown.ptr, 96, 16, a);
    free_bytes(first.ptr, 16, 1, a);
    return true;
}

} // namespace

TEST_CASE("with no limit every request reaches the parent") {
    fl_test t;
    for (int i = 0; i < 8; ++i) {
        CHECK(try_alloc_bytes(16, 1, t.a).err == ok);
    }
    CHECK(t.failing.requests() == 8);
    CHECK(t.failing.injected() == 0);
}

TEST_CASE("requests past fail_after fail with out_of_memory") {
    fl_test t{2};
    CHECK(try_alloc_bytes(16, 1, t.a).err == ok);
    CHECK(try_alloc_bytes(16, 1, t.a).err == ok);

    const alloc_result r = try_alloc_bytes(16, 1, t.a);
    CHECK(r.err == oom);
    CHECK(r.ptr == nullptr);
    CHECK(try_alloc_bytes(16, 1, t.a).err == oom);

    CHECK(t.failing.requests() == 4);
    CHECK(t.failing.injected() == 2);
}

TEST_CASE("fail_after zero fails the first request") {
    fl_test t{0};
    CHECK(try_alloc_bytes(16, 1, t.a).err == oom);
    CHECK(t.failing.injected() == 1);
}

TEST_CASE("resize and resize_in_place are fallible") {
    fl_test t{1};
    void *p = try_alloc_bytes(32, 1, t.a).ptr;
    REQUIRE(p != nullptr);
    set_bytes(p, kept, 32);

    CHECK(try_resize_bytes(p, 32, 64, 1, t.a).err == oom);
    CHECK(try_resize_bytes(p, 32, 16, 1, t.a).err == oom);
    CHECK(try_resize_bytes(nullptr, 0, 16, 1, t.a).err == oom);
    CHECK_FALSE(try_resize_bytes_in_place(p, 32, 64, 1, t.a));
    CHECK(filled(p, 32, kept));
    CHECK(t.failing.requests() == 5);
    CHECK(t.failing.injected() == 4);
}

TEST_CASE("an injected failure does not reach the parent") {
    fl_test t{1};
    void *p = try_alloc_bytes(16, 1, t.a).ptr;
    REQUIRE(p != nullptr);
    CHECK(try_alloc_bytes(16, 1, t.a).err == oom);

    failing_allocator direct{t.fb.to_allocator()};
    CHECK(try_alloc_bytes(16, 1, direct.to_allocator()).ptr == t.buf + 16);
}

TEST_CASE("free, free_all and query_features always pass through") {
    fl_test t{1};
    void *p = try_alloc_bytes(16, 1, t.a).ptr;
    REQUIRE(p != nullptr);
    CHECK(try_alloc_bytes(16, 1, t.a).err == oom);

    CHECK(try_free_bytes(p, 16, 1, t.a) == ok);
    CHECK(try_free_all(t.a) == ok);
    CHECK(query_features(t.a) == query_features(t.fb.to_allocator()));
    CHECK(t.failing.requests() == 2);
}

TEST_CASE("requests of size zero are not fallible") {
    fl_test t{0};
    void *p = try_alloc_bytes(16, 1, t.fb.to_allocator()).ptr;
    REQUIRE(p != nullptr);

    CHECK(try_alloc_bytes(0, 1, t.a).err == ok);
    CHECK(try_resize_bytes(p, 16, 0, 1, t.a).err == ok);
    CHECK(t.failing.requests() == 0);
    CHECK(t.failing.injected() == 0);
}

TEST_CASE("a parent's own failure is passed on and not counted as injected") {
    fl_test t;
    CHECK(try_alloc_bytes(1024, 1, t.a).err == oom);
    CHECK(try_alloc_bytes(8, 3, t.a).err == alloc_error::invalid_argument);
    CHECK(t.failing.requests() == 2);
    CHECK(t.failing.injected() == 0);
}

TEST_CASE("code under test cleans up at every failure point") {
    usize points = 0;
    {
        fl_test t;
        REQUIRE(build(t.a));
        points = t.failing.requests();
    }
    REQUIRE(points == 3);

    for (usize fail_after = 0; fail_after < points; ++fail_after) {
        CAPTURE(fail_after);
        fl_test t{fail_after};
        counting_allocator counting{t.a};

        CHECK_FALSE(build(counting.to_allocator()));
        CHECK(t.failing.injected() == 1);
        CHECK(counting.counts().failures == 1);
        CHECK(counting.counts().live_bytes == 0);
    }
}
