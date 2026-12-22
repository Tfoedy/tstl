#include <tstl/alloc.hpp>
#include <tstl/bit.hpp>
#include <tstl/fixed_buffer.hpp>

#include "crash.hpp"
#include "doctest.h"
#include "support.hpp"

#include <limits>
#include <string>

using namespace tstl;

namespace {

constexpr usize huge = std::numeric_limits<usize>::max() / 4;

struct helper_test {
    alignas(64) byte buf[256];
    fixed_buffer fb{view{dirtied(buf, sizeof buf), sizeof buf}};
    allocator a = fb.to_allocator();
};

struct alignas(32) wide {
    u64 v[4];
};

} // namespace

TEST_CASE("byte helpers pass requests through to the procedure") {
    helper_test t;
    void *p = alloc_bytes(32, 16, t.a);
    CHECK(p == t.buf);
    CHECK(filled(p, 32, byte{0}));

    void *q = alloc_bytes(32, 1, t.a, alloc_init::uninitialized);
    CHECK(filled(q, 32, dirty));

    q = resize_bytes(q, 32, 64, 1, t.a);
    CHECK(q == t.buf + 32);
    CHECK(filled(q, 32, dirty));
    CHECK(filled(static_cast<byte *>(q) + 32, 32, byte{0}));

    free_bytes(q, 64, 1, t.a);
    CHECK(try_alloc_bytes(1, 1, t.a).ptr == t.buf + 32);

    free_all(t.a);
    CHECK(try_alloc_bytes(1, 1, t.a).ptr == t.buf);
}

TEST_CASE("try_ byte helpers return the procedure's error") {
    helper_test t;
    CHECK(try_alloc_bytes(257, 1, t.a).err == oom);
    free_all(t.a);

    void *p = alloc_bytes(16, 1, t.a);
    const alloc_result r = try_resize_bytes(p, 16, 1000, 1, t.a);
    CHECK(r.err == oom);
    CHECK(r.ptr == nullptr);
}

TEST_CASE("try_resize_bytes_in_place reports whether the block stayed put") {
    helper_test t;
    void *older = alloc_bytes(16, 1, t.a);
    void *last = alloc_bytes(16, 1, t.a);
    CHECK(try_resize_bytes_in_place(last, 16, 32, 1, t.a));
    CHECK_FALSE(try_resize_bytes_in_place(older, 16, 32, 1, t.a));
    CHECK_FALSE(try_resize_bytes_in_place(last, 32, 1000, 1, t.a));
}

TEST_CASE("alloc<T> returns a zeroed view of count elements aligned for T") {
    helper_test t;
    const view<u32> v = alloc<u32>(8, t.a);
    CHECK(static_cast<void *>(v.ptr) == t.buf);
    CHECK(v.len == 8);
    CHECK(filled(v.ptr, 8 * sizeof(u32), byte{0}));

    const view<wide> w = alloc<wide>(2, t.a);
    CHECK(is_aligned(w.ptr, alignof(wide)));
    CHECK(w.len == 2);

    const view<u32> raw = alloc<u32>(4, t.a, alloc_init::uninitialized);
    CHECK(filled(raw.ptr, 4 * sizeof(u32), dirty));
}

TEST_CASE("zero count is an empty view, and freeing an empty view does nothing") {
    helper_test t;
    const alloc_view_result<u32> r = try_alloc<u32>(0, t.a);
    CHECK(r.err == ok);
    CHECK(r.items.ptr == nullptr);
    CHECK(r.items.len == 0);

    free(view<u32>{}, t.a);
}

TEST_CASE("free<T> gives the block back") {
    helper_test t;
    const view<u32> v = alloc<u32>(8, t.a);
    free(v, t.a);
    CHECK(alloc<u32>(1, t.a).ptr == v.ptr);
}

TEST_CASE("a count that overflows the byte size is out_of_memory, not a wrapped size") {
    helper_test t;
    CHECK(try_alloc<u64>(huge, t.a).err == oom);

    const view<u64> v = alloc<u64>(2, t.a);
    const alloc_view_result<u64> r = try_resize(v, huge, t.a);
    CHECK(r.err == oom);
    CHECK(r.items.ptr == nullptr);
}

TEST_CASE("resize<T> keeps the elements and zeroes the new ones") {
    helper_test t;
    view<u32> older = alloc<u32>(4, t.a);
    for (usize i = 0; i < older.len; ++i) {
        older[i] = static_cast<u32>(i + 1);
    }
    const view<u32> last = alloc<u32>(1, t.a);
    CHECK(last.len == 1);

    const view<u32> grown = resize(older, 8, t.a);
    CHECK(grown.ptr != older.ptr);
    CHECK(grown.len == 8);
    for (usize i = 0; i < 4; ++i) {
        CHECK(grown[i] == i + 1);
    }
    for (usize i = 4; i < 8; ++i) {
        CHECK(grown[i] == 0);
    }

    const alloc_view_result<u32> gone = try_resize(grown, 0, t.a);
    CHECK(gone.err == ok);
    CHECK(gone.items.ptr == nullptr);
    CHECK(gone.items.len == 0);
}

#if !TSTL_OS_WINDOWS
TEST_CASE("plain helpers panic with the size and the caller's line") {
    const int line = __LINE__ + 3;
    const std::string oom_out = stderr_of_abort([] {
        helper_test t;
        (void)alloc<u64>(1000, t.a);
    });
    CHECK(oom_out.find("out of memory (size 8000, alignment 8)") != std::string::npos);
    CHECK(oom_out.find("alloc.cpp:" + std::to_string(line)) != std::string::npos);

    const std::string overflow = stderr_of_abort([] {
        helper_test t;
        (void)alloc<u64>(huge, t.a);
    });
    const std::string largest = std::to_string(std::numeric_limits<usize>::max());
    CHECK(overflow.find("out of memory (size " + largest + ", alignment 8)") != std::string::npos);
}
#endif
