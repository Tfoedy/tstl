#include <tstl/allocator.hpp>
#include <tstl/counting_allocator.hpp>
#include <tstl/fixed_buffer.hpp>

#include "doctest.h"

using namespace tstl;

namespace {

constexpr auto ok = alloc_error::none;
constexpr auto oom = alloc_error::out_of_memory;

struct ct_test {
    alignas(64) byte buf[256];
    fixed_buffer fb{buf, sizeof buf};
    counting_allocator counting{fb.to_allocator()};
    allocator a = counting.to_allocator();

    const alloc_counts &counts() const { return counting.counts(); }

    void *alloc(usize size, usize align = 1) {
        const alloc_result r = try_alloc_bytes(size, align, a);
        REQUIRE(r.err == ok);
        return r.ptr;
    }
    void *resize(void *p, usize old_size, usize size) {
        const alloc_result r = try_resize_bytes(p, old_size, size, 1, a);
        REQUIRE(r.err == ok);
        return r.ptr;
    }
};

} // namespace

TEST_CASE("a new counter starts at zero") {
    ct_test t;
    CHECK(t.counts().allocs == 0);
    CHECK(t.counts().frees == 0);
    CHECK(t.counts().resizes == 0);
    CHECK(t.counts().failures == 0);
    CHECK(t.counts().live_bytes == 0);
    CHECK(t.counts().peak_bytes == 0);
}

TEST_CASE("query_features passes the parent's features through and counts nothing") {
    ct_test t;
    CHECK(query_features(t.a) == query_features(t.fb.to_allocator()));
    CHECK(t.counts().failures == 0);
    CHECK(t.counts().live_bytes == 0);
}

TEST_CASE("alloc and free count blocks and bytes") {
    ct_test t;
    void *p = t.alloc(16);
    void *q = t.alloc(48, 16);
    CHECK(t.counts().allocs == 2);
    CHECK(t.counts().live_bytes == 64);

    CHECK(try_free_bytes(q, 48, 16, t.a) == ok);
    CHECK(t.counts().frees == 1);
    CHECK(t.counts().live_bytes == 16);

    CHECK(try_free_bytes(p, 16, 1, t.a) == ok);
    CHECK(t.counts().frees == 2);
    CHECK(t.counts().live_bytes == 0);
}

TEST_CASE("a free the parent does not reclaim still counts") {
    ct_test t;
    void *older = t.alloc(32);
    void *newest = t.alloc(32);

    CHECK(try_free_bytes(older, 32, 1, t.a) == ok);
    CHECK(t.counts().live_bytes == 32);
    CHECK(try_free_bytes(newest, 32, 1, t.a) == ok);
    CHECK(t.counts().live_bytes == 0);
}

TEST_CASE("alloc of size zero and free of null are not counted") {
    ct_test t;
    CHECK(try_alloc_bytes(0, 1, t.a).err == ok);
    CHECK(try_free_bytes(nullptr, 0, 1, t.a) == ok);
    CHECK(try_resize_bytes(nullptr, 0, 0, 1, t.a).err == ok);
    CHECK(t.counts().allocs == 0);
    CHECK(t.counts().frees == 0);
    CHECK(t.counts().resizes == 0);
    CHECK(t.counts().live_bytes == 0);
}

TEST_CASE("resize changes live bytes by the difference") {
    ct_test t;
    void *p = t.alloc(32);

    p = t.resize(p, 32, 96);
    CHECK(t.counts().resizes == 1);
    CHECK(t.counts().live_bytes == 96);

    p = t.resize(p, 96, 8);
    CHECK(t.counts().resizes == 2);
    CHECK(t.counts().live_bytes == 8);

    p = t.resize(p, 8, 8);
    CHECK(t.counts().resizes == 3);
    CHECK(t.counts().live_bytes == 8);
}

TEST_CASE("a resize that moves the block counts as one resize") {
    ct_test t;
    void *older = t.alloc(16);
    t.alloc(16);

    void *moved = t.resize(older, 16, 64);
    CHECK(moved != older);
    CHECK(t.counts().allocs == 2);
    CHECK(t.counts().frees == 0);
    CHECK(t.counts().resizes == 1);
    CHECK(t.counts().live_bytes == 80);
}

TEST_CASE("resize of null counts as an alloc and resize to zero counts as a free") {
    ct_test t;
    void *p = t.resize(nullptr, 0, 40);
    CHECK(t.counts().allocs == 1);
    CHECK(t.counts().resizes == 0);
    CHECK(t.counts().live_bytes == 40);

    CHECK(t.resize(p, 40, 0) == nullptr);
    CHECK(t.counts().frees == 1);
    CHECK(t.counts().resizes == 0);
    CHECK(t.counts().live_bytes == 0);
}

TEST_CASE("resize_in_place counts like resize") {
    ct_test t;
    void *p = t.alloc(32);

    REQUIRE(try_resize_bytes_in_place(p, 32, 64, 1, t.a));
    CHECK(t.counts().resizes == 1);
    CHECK(t.counts().live_bytes == 64);

    REQUIRE(try_resize_bytes_in_place(p, 64, 16, 1, t.a));
    CHECK(t.counts().resizes == 2);
    CHECK(t.counts().live_bytes == 16);
}

TEST_CASE("peak keeps the highest live bytes") {
    ct_test t;
    void *p = t.alloc(64);
    void *q = t.alloc(32);
    CHECK(t.counts().peak_bytes == 96);

    CHECK(try_free_bytes(q, 32, 1, t.a) == ok);
    CHECK(try_free_bytes(p, 64, 1, t.a) == ok);
    CHECK(t.counts().live_bytes == 0);
    CHECK(t.counts().peak_bytes == 96);

    p = t.alloc(16);
    p = t.resize(p, 16, 128);
    CHECK(t.counts().peak_bytes == 128);
}

TEST_CASE("free_all sets live bytes to zero and keeps the rest") {
    ct_test t;
    t.alloc(64);
    t.alloc(32);

    CHECK(try_free_all(t.a) == ok);
    CHECK(t.counts().live_bytes == 0);
    CHECK(t.counts().allocs == 2);
    CHECK(t.counts().frees == 0);
    CHECK(t.counts().peak_bytes == 96);
}

TEST_CASE("a failed request only counts as a failure") {
    ct_test t;
    void *p = t.alloc(32);

    CHECK(try_alloc_bytes(1024, 1, t.a).err == oom);
    CHECK(try_alloc_bytes(8, 3, t.a).err == alloc_error::invalid_argument);
    CHECK(try_free_bytes(p, 32, 3, t.a) == alloc_error::invalid_argument);
    CHECK(try_resize_bytes(p, 32, 1024, 1, t.a).err == oom);
    CHECK_FALSE(try_resize_bytes_in_place(p, 32, 1024, 1, t.a));

    alloc_request
        query{alloc_mode::query_features, alloc_flags::none, 0, 1, nullptr, 0, std::source_location::current()};
    CHECK(t.a.procedure(t.a.data, query).err == alloc_error::invalid_argument);

    CHECK(t.counts().failures == 6);
    CHECK(t.counts().allocs == 1);
    CHECK(t.counts().frees == 0);
    CHECK(t.counts().resizes == 0);
    CHECK(t.counts().live_bytes == 32);
    CHECK(t.counts().peak_bytes == 32);
}

TEST_CASE("reset sets every count back to zero") {
    ct_test t;
    void *p = t.alloc(32);
    CHECK(try_alloc_bytes(1024, 1, t.a).err == oom);
    p = t.resize(p, 32, 64);

    t.counting.reset();
    CHECK(t.counts().allocs == 0);
    CHECK(t.counts().frees == 0);
    CHECK(t.counts().resizes == 0);
    CHECK(t.counts().failures == 0);
    CHECK(t.counts().live_bytes == 0);
    CHECK(t.counts().peak_bytes == 0);
}
