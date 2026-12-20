#include "doctest.h"

#include <tstl/bit.hpp>
#include <tstl/fixed_buffer.hpp>
#include <tstl/mem.hpp>

using namespace tstl;

namespace {

constexpr byte dirty{0xCD};
constexpr auto ok = alloc_error::none;
constexpr auto oom = alloc_error::out_of_memory;

struct fb_test {
    alignas(64) byte buf[256];
    fixed_buffer fb{buf, sizeof buf};

    fb_test() { set_bytes(buf, dirty, sizeof buf); }

    TSTL_NO_INLINE alloc_result
    request(alloc_mode mode, usize size, usize align, void *old, usize old_size, alloc_flags flags) {
        const allocator a = fb.to_allocator();
        return a.procedure(a.data, {mode, flags, size, align, old, old_size, std::source_location::current()});
    }
    alloc_result alloc(usize size, usize align = 1, alloc_flags flags = alloc_flags::none) {
        return request(alloc_mode::alloc, size, align, nullptr, 0, flags);
    }
    alloc_result free(void *p, usize size, usize align = 1) {
        return request(alloc_mode::free, 0, align, p, size, alloc_flags::none);
    }
    alloc_result free_all() { return request(alloc_mode::free_all, 0, 1, nullptr, 0, alloc_flags::none); }
    alloc_result resize(void *p, usize old_size, usize size, usize align = 1, alloc_flags flags = alloc_flags::none) {
        return request(alloc_mode::resize, size, align, p, old_size, flags);
    }
    alloc_result resize_in_place(void *p, usize old_size, usize size) {
        return request(alloc_mode::resize_in_place, size, 1, p, old_size, alloc_flags::none);
    }
};

bool filled(const void *p, usize n, byte value) {
    for (usize i = 0; i < n; ++i) {
        if (static_cast<const byte *>(p)[i] != value) {
            return false;
        }
    }
    return true;
}

} // namespace

TEST_CASE("alloc bumps through the buffer until it is full") {
    fb_test t;
    CHECK(t.alloc(16).ptr == t.buf);
    CHECK(t.alloc(16).ptr == t.buf + 16);

    const alloc_result full = t.alloc(225);
    CHECK(full.err == oom);
    CHECK(full.ptr == nullptr);
    CHECK(t.alloc(static_cast<usize>(-1)).err == oom);

    CHECK(t.alloc(224).ptr == t.buf + 32);
    CHECK(t.alloc(1).err == oom);
}

TEST_CASE("alloc of size zero is null without error") {
    fb_test t;
    const alloc_result r = t.alloc(0);
    CHECK(r.err == ok);
    CHECK(r.ptr == nullptr);
}

TEST_CASE("new memory is zeroed unless non_zeroed is passed") {
    fb_test t;
    CHECK(filled(t.alloc(32).ptr, 32, byte{0}));
    CHECK(filled(t.alloc(32, 1, alloc_flags::non_zeroed).ptr, 32, dirty));

    REQUIRE(t.free_all().err == ok);
    void *p = t.alloc(32, 1, alloc_flags::non_zeroed).ptr;
    set_bytes(p, byte{0xAA}, 32);
    REQUIRE(t.free(p, 32).err == ok);
    CHECK(filled(t.alloc(32).ptr, 32, byte{0}));
}

TEST_CASE("alignment pads the cursor and the padding counts against capacity") {
    fb_test t;
    REQUIRE(t.alloc(1).ptr == t.buf);
    CHECK(t.alloc(241, 16).err == oom);
    CHECK(t.alloc(240, 16).ptr == t.buf + 16);
}

TEST_CASE("every power-of-two alignment is honoured, even from an unaligned buffer") {
    alignas(128) byte buf[1024];
    fixed_buffer fb(buf + 1, sizeof buf - 1);
    const allocator a = fb.to_allocator();

    for (usize align = 1; align <= 128; align *= 2) {
        const alloc_result r = a.procedure(a.data, {alloc_mode::alloc, alloc_flags::none, 1, align, nullptr, 0, {}});
        REQUIRE(r.err == ok);
        CHECK(is_aligned(r.ptr, align));
    }
}

TEST_CASE("free gives back only the most recent block") {
    fb_test t;
    void *a = t.alloc(16).ptr;
    void *b = t.alloc(16).ptr;

    CHECK(t.free(a, 16).err == ok);
    CHECK(t.free(b, 16).err == ok);
    CHECK(t.alloc(16).ptr == b);
    CHECK(t.free(nullptr, 0).err == ok);

    for (int i = 0; i < 1000; ++i) {
        void *p = t.alloc(128, 16).ptr;
        REQUIRE(p != nullptr);
        REQUIRE(t.free(p, 128, 16).err == ok);
    }
}

TEST_CASE("free_all starts over") {
    fb_test t;
    REQUIRE(t.alloc(200).err == ok);
    CHECK(t.free_all().err == ok);
    CHECK(t.alloc(256).ptr == t.buf);
}

TEST_CASE("misuse is reported, not acted on") {
    fb_test t;
    byte other[16];
    REQUIRE(t.alloc(64).err == ok);

    for (usize align : {usize{0}, usize{3}, usize{12}}) {
        const alloc_result r = t.alloc(8, align);
        CHECK(r.err == alloc_error::invalid_argument);
        CHECK(r.ptr == nullptr);
    }
    CHECK(t.free(t.buf, 8, 3).err == alloc_error::invalid_argument);

    CHECK(t.free(other, 16).err == alloc_error::invalid_pointer);
    CHECK(t.free(t.buf + 64, 16).err == alloc_error::invalid_pointer);
    CHECK(t.free(t.buf, 100).err == alloc_error::invalid_pointer);
    CHECK(t.free(t.buf + 1, 8, 16).err == alloc_error::invalid_pointer);
    CHECK(t.alloc(1).ptr == t.buf + 64);
}

TEST_CASE("resize follows the null table") {
    fb_test t;
    const alloc_result fresh = t.resize(nullptr, 0, 16);
    CHECK(fresh.ptr == t.buf);
    CHECK(filled(fresh.ptr, 16, byte{0}));

    CHECK(t.resize(fresh.ptr, 16, 16).ptr == fresh.ptr);

    const alloc_result gone = t.resize(fresh.ptr, 16, 0);
    CHECK(gone.err == ok);
    CHECK(gone.ptr == nullptr);
    CHECK(t.alloc(1).ptr == t.buf);
}

TEST_CASE("resize grows and shrinks the most recent block in place") {
    fb_test t;
    void *p = t.alloc(16).ptr;
    set_bytes(p, byte{0xAA}, 16);

    REQUIRE(t.resize(p, 16, 48).ptr == p);
    CHECK(filled(p, 16, byte{0xAA}));
    CHECK(filled(static_cast<byte *>(p) + 16, 32, byte{0}));

    REQUIRE(t.resize(p, 48, 64, 1, alloc_flags::non_zeroed).ptr == p);
    CHECK(filled(static_cast<byte *>(p) + 48, 16, dirty));

    REQUIRE(t.resize(p, 64, 8).ptr == p);
    CHECK(t.alloc(1).ptr == t.buf + 8);
}

TEST_CASE("resize of an older block shrinks in place and moves to grow") {
    fb_test t;
    void *p = t.alloc(32).ptr;
    set_bytes(p, byte{0xAA}, 32);
    REQUIRE(t.alloc(16).err == ok);

    REQUIRE(t.resize(p, 32, 16).ptr == p);
    CHECK(t.alloc(1).ptr == t.buf + 48);

    const alloc_result moved = t.resize(p, 16, 32, 16);
    REQUIRE(moved.err == ok);
    CHECK(moved.ptr == t.buf + 64);
    CHECK(filled(moved.ptr, 16, byte{0xAA}));
    CHECK(filled(static_cast<byte *>(moved.ptr) + 16, 16, byte{0}));
}

TEST_CASE("a failed resize leaves the block and the cursor untouched") {
    fb_test t;
    void *p = t.alloc(16).ptr;
    set_bytes(p, byte{0xAA}, 16);

    const alloc_result r = t.resize(p, 16, 1024);
    CHECK(r.err == oom);
    CHECK(r.ptr == nullptr);
    CHECK(filled(p, 16, byte{0xAA}));
    CHECK(t.alloc(1).ptr == t.buf + 16);
}

TEST_CASE("resize_in_place never moves") {
    fb_test t;
    void *a = t.alloc(16).ptr;
    set_bytes(a, byte{0xAA}, 16);
    void *b = t.alloc(16).ptr;

    CHECK(t.resize_in_place(b, 16, 32).ptr == b);
    CHECK(t.resize_in_place(b, 32, 8).ptr == b);
    CHECK(t.resize_in_place(a, 16, 8).ptr == a);

    const alloc_result r = t.resize_in_place(a, 8, 32);
    CHECK(r.err == oom);
    CHECK(r.ptr == nullptr);
    CHECK(filled(a, 8, byte{0xAA}));

    CHECK(t.resize_in_place(nullptr, 0, 16).err == alloc_error::invalid_argument);
    CHECK(t.resize_in_place(b, 8, 0).err == alloc_error::invalid_argument);
}

TEST_CASE("query_features reports every mode") {
    fb_test t;
    alloc_features features = 0;
    REQUIRE(t.request(alloc_mode::query_features, 0, 1, &features, 0, alloc_flags::none).err == ok);
    for (u32 mode = 0; mode <= static_cast<u32>(alloc_mode::query_features); ++mode) {
        CHECK(has_feature(features, static_cast<alloc_mode>(mode)));
    }
    CHECK(
        t.request(alloc_mode::query_features, 0, 1, nullptr, 0, alloc_flags::none).err
        == alloc_error::invalid_argument);
}

TEST_CASE("allocators compare equal only for the same buffer") {
    fb_test t1;
    fb_test t2;
    CHECK(t1.fb.to_allocator() == t1.fb.to_allocator());
    CHECK_FALSE(t1.fb.to_allocator() == t2.fb.to_allocator());
}
