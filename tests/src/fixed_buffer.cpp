#include <tstl/alloc.hpp>
#include <tstl/fixed_buffer.hpp>
#include <tstl/mem.hpp>

#include "crash.hpp"
#include "doctest.h"
#include "support.hpp"

#include <string>

using namespace tstl;

namespace {

struct fb_test {
    alignas(64) byte buf[256];
    fixed_buffer fb{view{dirtied(buf, sizeof buf), sizeof buf}};
    allocator a = fb.to_allocator();

    alloc_result alloc(usize size, usize align = 1, alloc_init init = alloc_init::zeroed) {
        return try_alloc_bytes(size, align, a, init);
    }
    void free(void *p, usize size, usize align = 1) { free_bytes(p, size, align, a); }
    alloc_result resize(void *p, usize old_size, usize size, usize align = 1, alloc_init init = alloc_init::zeroed) {
        return try_resize_bytes(p, old_size, size, align, a, init);
    }
    bool resize_in_place(void *p, usize old_size, usize size) {
        return try_resize_bytes_in_place(p, old_size, size, 1, a);
    }
};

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

TEST_CASE("new memory is zeroed unless uninitialized is passed") {
    fb_test t;
    CHECK(filled(t.alloc(32).ptr, 32, byte{0}));
    CHECK(filled(t.alloc(32, 1, alloc_init::uninitialized).ptr, 32, dirty));

    free_all(t.a);
    void *p = t.alloc(32, 1, alloc_init::uninitialized).ptr;
    set_bytes(p, byte{0xAA}, 32);
    t.free(p, 32);
    CHECK(filled(t.alloc(32).ptr, 32, byte{0}));
}

TEST_CASE("alignment pads the cursor and the padding counts against capacity") {
    fb_test t;
    REQUIRE(t.alloc(1).ptr == t.buf);
    CHECK(t.alloc(241, 16).err == oom);
    CHECK(t.alloc(240, 16).ptr == t.buf + 16);
}

TEST_CASE("free gives back only the most recent block") {
    fb_test t;
    void *a = t.alloc(16).ptr;
    void *b = t.alloc(16).ptr;

    t.free(a, 16);
    t.free(b, 16);
    CHECK(t.alloc(16).ptr == b);

    for (int i = 0; i < 1000; ++i) {
        void *p = t.alloc(128, 16).ptr;
        REQUIRE(p != nullptr);
        t.free(p, 128, 16);
    }
}

TEST_CASE("free_all starts over") {
    fb_test t;
    REQUIRE(t.alloc(200).err == ok);
    free_all(t.a);
    CHECK(t.alloc(256).ptr == t.buf);
}

TEST_CASE("resize grows and shrinks the most recent block in place") {
    fb_test t;
    void *p = t.alloc(16).ptr;
    set_bytes(p, byte{0xAA}, 16);

    REQUIRE(t.resize(p, 16, 48).ptr == p);
    CHECK(filled(p, 16, byte{0xAA}));
    CHECK(filled(static_cast<byte *>(p) + 16, 32, byte{0}));

    REQUIRE(t.resize(p, 48, 64, 1, alloc_init::uninitialized).ptr == p);
    CHECK(filled(static_cast<byte *>(p) + 48, 16, dirty));

    REQUIRE(t.resize(p, 64, 8).ptr == p);
    CHECK(t.alloc(1).ptr == t.buf + 8);
}

TEST_CASE("resize of an older block shrinks in place and moves to grow") {
    fb_test t;
    void *p = t.alloc(32).ptr;
    set_bytes(p, byte{0xAA}, 32);
    REQUIRE(t.alloc(16).err == ok);

    REQUIRE(t.resize(p, 32, 32).ptr == p);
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

    CHECK(t.resize_in_place(b, 16, 32));
    CHECK(t.resize_in_place(b, 32, 8));
    CHECK(t.resize_in_place(a, 16, 8));

    CHECK_FALSE(t.resize_in_place(a, 8, 32));
    CHECK(filled(a, 8, byte{0xAA}));
}

TEST_CASE("an empty buffer has room only for empty blocks") {
    fixed_buffer fb{view<byte>{}};
    const allocator a = fb.to_allocator();
    CHECK(fb.capacity() == 0);
    CHECK(try_alloc_bytes(0, 1, a).err == ok);
    CHECK(try_alloc_bytes(1, 1, a).err == oom);
    free_all(a);
}

TEST_CASE("capacity, used and remaining follow the cursor") {
    fb_test t;
    REQUIRE(t.alloc(1).err == ok);
    REQUIRE(t.alloc(16, 16).err == ok);
    CHECK(t.fb.capacity() == 256);
    CHECK(t.fb.used() == 32);
    CHECK(t.fb.remaining() == 224);
}

#if TSTL_DEBUG && !TSTL_ASAN
TEST_CASE("bytes given up are filled with 0xDD") {
    constexpr byte dead{0xDD};
    fb_test t;
    void *older = t.alloc(16).ptr;
    void *newest = t.alloc(16).ptr;

    t.free(older, 16);
    CHECK(filled(t.buf, 16, dead));
    REQUIRE(t.resize(newest, 16, 8).err == ok);
    CHECK(filled(t.buf + 16, 8, byte{0}));
    CHECK(filled(t.buf + 24, 8, dead));
    free_all(t.a);
    CHECK(filled(t.buf, 32, dead));
}
#endif

#if TSTL_ASAN
extern "C" int __asan_address_is_poisoned(void const volatile *addr);

TEST_CASE("only live blocks are addressable, and the buffer is given back clean") {
    alignas(64) byte buf[64];
    {
        fixed_buffer fb{buf};
        const allocator a = fb.to_allocator();
        CHECK(__asan_address_is_poisoned(buf));
        void *p = alloc_bytes(16, 1, a);
        CHECK_FALSE(__asan_address_is_poisoned(buf + 15));
        CHECK(__asan_address_is_poisoned(buf + 16));
        free_bytes(p, 16, 1, a);
        CHECK(__asan_address_is_poisoned(buf));
    }
    CHECK_FALSE(__asan_address_is_poisoned(buf));
    CHECK_FALSE(__asan_address_is_poisoned(buf + 63));
}
#endif

#if !TSTL_OS_WINDOWS && TSTL_DEBUG
TEST_CASE("freeing or resizing what is not a live block asserts at the caller's line") {
    fb_test t;
    byte other[16];
    REQUIRE(t.alloc(64).err == ok);

    const auto freeing = [&](void *p, usize size, usize align) {
        return stderr_of_abort([&] { t.free(p, size, align); });
    };
    CHECK(freeing(other, 16, 1).find("not a live block") != std::string::npos);
    CHECK(freeing(t.buf + 64, 16, 1).find("not a live block") != std::string::npos);
    CHECK(freeing(t.buf, 100, 1).find("not a live block") != std::string::npos);
    CHECK(freeing(t.buf + 1, 8, 16).find("not a live block") != std::string::npos);

    const int line = __LINE__ + 1;
    const std::string out = stderr_of_abort([&] { (void)try_resize_bytes(other, 16, 32, 1, t.a); });
    CHECK(out.find("not a live block") != std::string::npos);
    CHECK(out.find("fixed_buffer.cpp:" + std::to_string(line)) != std::string::npos);
}
#endif
