#include <tstl/allocator.hpp>
#include <tstl/bit.hpp>
#include <tstl/fixed_buffer.hpp>
#include <tstl/mem.hpp>

#include "crash.hpp"
#include "doctest.h"

#include <limits>

using namespace tstl;

namespace {

constexpr byte dirty{0xCD};
constexpr auto ok = alloc_error::none;
constexpr auto oom = alloc_error::out_of_memory;
constexpr auto bad_arg = alloc_error::invalid_argument;
constexpr usize huge = std::numeric_limits<usize>::max() / 4;

TSTL_NO_INLINE allocator opaque(allocator a) {
    return a;
}

byte *dirtied(byte *p, usize n) {
    set_bytes(p, dirty, n);
    return p;
}

struct helper_test {
    alignas(64) byte buf[256];
    fixed_buffer fb{dirtied(buf, sizeof buf), sizeof buf};
    allocator a = opaque(fb.to_allocator());
};

bool filled(const void *p, usize n, byte value) {
    for (usize i = 0; i < n; ++i) {
        if (static_cast<const byte *>(p)[i] != value) {
            return false;
        }
    }
    return true;
}

struct alignas(32) wide {
    u64 v[4];
};

} // namespace

TEST_CASE("query_features and supports see the modes of the allocator") {
    helper_test t;
    const alloc_features features = query_features(t.a);
    CHECK(has_feature(features, alloc_mode::alloc));
    CHECK(has_feature(features, alloc_mode::resize_in_place));
    CHECK(supports(t.a, alloc_mode::free_all));
}

TEST_CASE("byte helpers pass requests through to the procedure") {
    helper_test t;
    void *p = alloc_bytes(32, 16, t.a);
    CHECK(p == t.buf);
    CHECK(filled(p, 32, byte{0}));

    void *q = alloc_bytes(32, 1, t.a, alloc_flags::non_zeroed);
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
    CHECK(try_alloc_bytes(1, 3, t.a).err == bad_arg);
    CHECK(try_free_bytes(t.buf + 100, 1, 1, t.a) == alloc_error::invalid_pointer);
    CHECK(try_free_all(t.a) == ok);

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

    const view<u32> raw = alloc<u32>(4, t.a, alloc_flags::non_zeroed);
    CHECK(filled(raw.ptr, 4 * sizeof(u32), dirty));
}

TEST_CASE("zero count is an empty view, and freeing an empty view does nothing") {
    helper_test t;
    const alloc_view_result<u32> r = try_alloc<u32>(0, t.a);
    CHECK(r.err == ok);
    CHECK(r.items.ptr == nullptr);
    CHECK(r.items.len == 0);

    CHECK(try_free(view<u32>{}, t.a) == ok);
    free(view<u32>{}, t.a);
}

TEST_CASE("free<T> gives the block back") {
    helper_test t;
    const view<u32> v = alloc<u32>(8, t.a);
    free(v, t.a);
    CHECK(alloc<u32>(1, t.a).ptr == v.ptr);
}

TEST_CASE("a count that overflows the byte size is invalid_argument, not a wrapped size") {
    helper_test t;
    CHECK(try_alloc<u64>(huge, t.a).err == bad_arg);

    view<u64> v = alloc<u64>(2, t.a);
    const alloc_view_result<u64> r = try_resize(v, huge, t.a);
    CHECK(r.err == bad_arg);
    CHECK(r.items.ptr == nullptr);

    CHECK_FALSE(try_resize_in_place(v, huge, t.a));
    CHECK(v.len == 2);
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

TEST_CASE("try_resize_in_place<T> updates len only on success") {
    helper_test t;
    view<u32> older = alloc<u32>(4, t.a);
    view<u32> last = alloc<u32>(4, t.a);

    CHECK(try_resize_in_place(last, 8, t.a));
    CHECK(last.len == 8);

    CHECK_FALSE(try_resize_in_place(older, 8, t.a));
    CHECK(older.len == 4);

    CHECK(try_resize_in_place(older, 2, t.a));
    CHECK(older.len == 2);
}

#if TSTL_OS_POSIX
TEST_CASE("plain helpers panic with the error and the caller's line") {
    const int line = __LINE__ + 3;
    const std::string oom_out = stderr_of_abort([] {
        helper_test t;
        (void)alloc<u64>(1000, t.a);
    });
    CHECK(oom_out.find("allocation failed: out_of_memory") != std::string::npos);
    CHECK(oom_out.find("allocator.cpp:" + std::to_string(line)) != std::string::npos);

    const std::string bad_free = stderr_of_abort([] {
        helper_test t;
        free(view<u32>{reinterpret_cast<u32 *>(t.buf + 64), 1}, t.a);
    });
    CHECK(bad_free.find("allocation failed: invalid_pointer") != std::string::npos);
}
#endif
