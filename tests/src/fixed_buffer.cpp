// Note: this is AI gen
// The priority is on writing the library. The tests will be reviewed/rewritten later on (maybe), for now, this is
// alright.

#include "doctest.h"

#include <tstl/fixed_buffer.hpp>

using namespace tstl;

namespace {

TSTL_NO_INLINE alloc_result call(allocator a, alloc_mode mode, usize size) {
    const alloc_request req{
        .mode = mode,
        .size = size,
        .alignment = 1,
        .old_ptr = nullptr,
        .old_size = 0,
        .loc = std::source_location::current(),
    };
    return a.procedure(a.data, req);
}

} // namespace

TEST_CASE("fixed_buffer hands out consecutive blocks") {
    alignas(16) byte buf[64];
    fixed_buffer fb(buf, sizeof buf);
    const allocator a = fb.to_allocator();

    const alloc_result r1 = call(a, alloc_mode::alloc, 16);
    const alloc_result r2 = call(a, alloc_mode::alloc, 16);

    REQUIRE(r1.err == alloc_error::none);
    REQUIRE(r2.err == alloc_error::none);
    CHECK(r1.ptr == buf);
    CHECK(r2.ptr == buf + 16);
}

TEST_CASE("fixed_buffer blocks do not overlap") {
    alignas(16) byte buf[64];
    fixed_buffer fb(buf, sizeof buf);
    const allocator a = fb.to_allocator();

    auto *p1 = static_cast<byte *>(call(a, alloc_mode::alloc, 16).ptr);
    auto *p2 = static_cast<byte *>(call(a, alloc_mode::alloc, 16).ptr);
    REQUIRE(p1 != nullptr);
    REQUIRE(p2 != nullptr);

    for (usize i = 0; i < 16; ++i) {
        p1[i] = byte{0xAA};
        p2[i] = byte{0x55};
    }
    for (usize i = 0; i < 16; ++i) {
        CHECK(p1[i] == byte{0xAA});
        CHECK(p2[i] == byte{0x55});
    }
}

TEST_CASE("fixed_buffer can be filled exactly") {
    alignas(16) byte buf[64];
    fixed_buffer fb(buf, sizeof buf);
    const allocator a = fb.to_allocator();

    CHECK(call(a, alloc_mode::alloc, 64).err == alloc_error::none);

    const alloc_result r = call(a, alloc_mode::alloc, 1);
    CHECK(r.err == alloc_error::out_of_memory);
    CHECK(r.ptr == nullptr);
}

TEST_CASE("fixed_buffer reports out_of_memory and stays usable") {
    alignas(16) byte buf[64];
    fixed_buffer fb(buf, sizeof buf);
    const allocator a = fb.to_allocator();

    REQUIRE(call(a, alloc_mode::alloc, 48).err == alloc_error::none);

    const alloc_result big = call(a, alloc_mode::alloc, 32);
    CHECK(big.err == alloc_error::out_of_memory);
    CHECK(big.ptr == nullptr);

    const alloc_result small = call(a, alloc_mode::alloc, 16);
    CHECK(small.err == alloc_error::none);
    CHECK(small.ptr == buf + 48);
}

TEST_CASE("fixed_buffer rejects a size that would overflow the offset") {
    alignas(16) byte buf[64];
    fixed_buffer fb(buf, sizeof buf);
    const allocator a = fb.to_allocator();

    REQUIRE(call(a, alloc_mode::alloc, 16).err == alloc_error::none);
    CHECK(call(a, alloc_mode::alloc, static_cast<usize>(-1)).err == alloc_error::out_of_memory);
}

TEST_CASE("fixed_buffer returns null without error for size zero") {
    alignas(16) byte buf[64];
    fixed_buffer fb(buf, sizeof buf);
    const allocator a = fb.to_allocator();

    const alloc_result r = call(a, alloc_mode::alloc, 0);
    CHECK(r.err == alloc_error::none);
    CHECK(r.ptr == nullptr);
    CHECK(call(a, alloc_mode::alloc, 16).ptr == buf);
}

TEST_CASE("fixed_buffer reports the modes it does not support") {
    alignas(16) byte buf[64];
    fixed_buffer fb(buf, sizeof buf);
    const allocator a = fb.to_allocator();

    for (alloc_mode mode :
         {alloc_mode::free,
          alloc_mode::free_all,
          alloc_mode::resize,
          alloc_mode::resize_in_place,
          alloc_mode::query_features}) {
        const alloc_result r = call(a, mode, 16);
        CHECK(r.err == alloc_error::mode_unsupported);
        CHECK(r.ptr == nullptr);
    }
}

TEST_CASE("fixed_buffer handles compare equal only for the same buffer") {
    alignas(16) byte buf1[16];
    alignas(16) byte buf2[16];
    fixed_buffer fb1(buf1, sizeof buf1);
    fixed_buffer fb2(buf2, sizeof buf2);

    CHECK(fb1.to_allocator() == fb1.to_allocator());
    CHECK_FALSE(fb1.to_allocator() == fb2.to_allocator());
}
