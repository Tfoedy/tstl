// Note: this is AI gen
// The priority is on writing the library. The tests will be reviewed/rewritten later on (maybe), for now, this is
// alright.

#include "doctest.h"

#include <tstl/bit.hpp>
#include <tstl/fixed_buffer.hpp>

using namespace tstl;

namespace {

constexpr byte dirty{0xCD};

struct fixture {
    alignas(64) byte buf[256];
    fixed_buffer fb{buf, sizeof buf};
    allocator a = fb.to_allocator();

    fixture() {
        for (byte &b : buf) {
            b = dirty;
        }
    }
};

TSTL_NO_INLINE alloc_result
call(allocator a, alloc_mode mode, usize size, usize alignment, void *old_ptr, usize old_size, alloc_flags flags) {
    const alloc_request req{
        .mode = mode,
        .flags = flags,
        .size = size,
        .alignment = alignment,
        .old_ptr = old_ptr,
        .old_size = old_size,
        .loc = std::source_location::current(),
    };
    return a.procedure(a.data, req);
}

alloc_result req_alloc(allocator a, usize size, usize alignment = 1, alloc_flags flags = alloc_flags::none) {
    return call(a, alloc_mode::alloc, size, alignment, nullptr, 0, flags);
}

alloc_result req_free(allocator a, void *ptr, usize size, usize alignment = 1) {
    return call(a, alloc_mode::free, 0, alignment, ptr, size, alloc_flags::none);
}

alloc_result req_free_all(allocator a) {
    return call(a, alloc_mode::free_all, 0, 1, nullptr, 0, alloc_flags::none);
}

alloc_result req_resize(
    allocator a,
    void *ptr,
    usize old_size,
    usize size,
    usize alignment = 1,
    alloc_flags flags = alloc_flags::none) {
    return call(a, alloc_mode::resize, size, alignment, ptr, old_size, flags);
}

alloc_result req_resize_in_place(allocator a, void *ptr, usize old_size, usize size, usize alignment = 1) {
    return call(a, alloc_mode::resize_in_place, size, alignment, ptr, old_size, alloc_flags::none);
}

void fill(void *ptr, usize size, byte value) {
    auto *p = static_cast<byte *>(ptr);
    for (usize i = 0; i < size; ++i) {
        p[i] = value;
    }
}

bool all_equal(const void *ptr, usize size, byte value) {
    const auto *p = static_cast<const byte *>(ptr);
    for (usize i = 0; i < size; ++i) {
        if (p[i] != value) {
            return false;
        }
    }
    return true;
}

} // namespace

TEST_CASE("fixed_buffer hands out consecutive blocks") {
    fixture f;
    const alloc_result r1 = req_alloc(f.a, 16);
    const alloc_result r2 = req_alloc(f.a, 16);

    REQUIRE(r1.err == alloc_error::none);
    REQUIRE(r2.err == alloc_error::none);
    CHECK(r1.ptr == f.buf);
    CHECK(r2.ptr == f.buf + 16);
}

TEST_CASE("fixed_buffer blocks do not overlap") {
    fixture f;
    void *p1 = req_alloc(f.a, 16).ptr;
    void *p2 = req_alloc(f.a, 16).ptr;
    REQUIRE(p1 != nullptr);
    REQUIRE(p2 != nullptr);

    fill(p1, 16, byte{0xAA});
    fill(p2, 16, byte{0x55});
    CHECK(all_equal(p1, 16, byte{0xAA}));
    CHECK(all_equal(p2, 16, byte{0x55}));
}

TEST_CASE("fixed_buffer can be filled exactly") {
    fixture f;
    CHECK(req_alloc(f.a, sizeof f.buf).err == alloc_error::none);

    const alloc_result r = req_alloc(f.a, 1);
    CHECK(r.err == alloc_error::out_of_memory);
    CHECK(r.ptr == nullptr);
}

TEST_CASE("fixed_buffer reports out_of_memory and stays usable") {
    fixture f;
    REQUIRE(req_alloc(f.a, 240).err == alloc_error::none);

    const alloc_result big = req_alloc(f.a, 32);
    CHECK(big.err == alloc_error::out_of_memory);
    CHECK(big.ptr == nullptr);

    const alloc_result small = req_alloc(f.a, 16);
    CHECK(small.err == alloc_error::none);
    CHECK(small.ptr == f.buf + 240);
}

TEST_CASE("fixed_buffer rejects a size that would overflow the offset") {
    fixture f;
    REQUIRE(req_alloc(f.a, 16).err == alloc_error::none);
    CHECK(req_alloc(f.a, static_cast<usize>(-1)).err == alloc_error::out_of_memory);
}

TEST_CASE("fixed_buffer returns null without error for size zero") {
    fixture f;
    const alloc_result r = req_alloc(f.a, 0);
    CHECK(r.err == alloc_error::none);
    CHECK(r.ptr == nullptr);
    CHECK(req_alloc(f.a, 16).ptr == f.buf);
}

TEST_CASE("fixed_buffer zeroes new blocks unless asked not to") {
    fixture f;
    void *zeroed = req_alloc(f.a, 32).ptr;
    void *raw = req_alloc(f.a, 32, 1, alloc_flags::non_zeroed).ptr;
    REQUIRE(zeroed != nullptr);
    REQUIRE(raw != nullptr);

    CHECK(all_equal(zeroed, 32, byte{0}));
    CHECK(all_equal(raw, 32, dirty));
}

TEST_CASE("fixed_buffer zeroes reused memory") {
    fixture f;
    void *p = req_alloc(f.a, 32).ptr;
    fill(p, 32, byte{0xAA});
    REQUIRE(req_free_all(f.a).err == alloc_error::none);

    void *q = req_alloc(f.a, 32).ptr;
    REQUIRE(q == p);
    CHECK(all_equal(q, 32, byte{0}));
}

TEST_CASE("fixed_buffer inserts padding for alignment") {
    fixture f;
    REQUIRE(req_alloc(f.a, 1).ptr == f.buf);

    const alloc_result r = req_alloc(f.a, 8, 16);
    REQUIRE(r.err == alloc_error::none);
    CHECK(r.ptr == f.buf + 16);
}

TEST_CASE("fixed_buffer packs blocks tightly with alignment 1") {
    fixture f;
    CHECK(req_alloc(f.a, 1).ptr == f.buf);
    CHECK(req_alloc(f.a, 1).ptr == f.buf + 1);
}

TEST_CASE("fixed_buffer counts padding against capacity") {
    fixture f;
    REQUIRE(req_alloc(f.a, 1).err == alloc_error::none);

    CHECK(req_alloc(f.a, 241, 16).err == alloc_error::out_of_memory);
    CHECK(req_alloc(f.a, 240, 16).ptr == f.buf + 16);
}

TEST_CASE("fixed_buffer aligns the address even when the buffer is unaligned") {
    alignas(64) byte buf[64];
    fixed_buffer fb(buf + 1, sizeof buf - 1);
    const allocator a = fb.to_allocator();

    const alloc_result r = req_alloc(a, 4, 8);
    REQUIRE(r.err == alloc_error::none);
    CHECK(is_aligned(r.ptr, 8));
    CHECK(r.ptr == buf + 8);
}

TEST_CASE("fixed_buffer honours every power-of-two alignment") {
    fixture f;
    for (usize alignment = 1; alignment <= 64; alignment *= 2) {
        REQUIRE(req_alloc(f.a, 1).err == alloc_error::none);
        const alloc_result r = req_alloc(f.a, 1, alignment);
        REQUIRE(r.err == alloc_error::none);
        CHECK(is_aligned(r.ptr, alignment));
    }
}

TEST_CASE("fixed_buffer rejects alignments that are not powers of two") {
    fixture f;
    for (usize alignment : {usize{0}, usize{3}, usize{12}}) {
        const alloc_result r = req_alloc(f.a, 8, alignment);
        CHECK(r.err == alloc_error::invalid_argument);
        CHECK(r.ptr == nullptr);
    }
}

TEST_CASE("fixed_buffer reuses the most recent block after freeing it") {
    fixture f;
    void *p1 = req_alloc(f.a, 16).ptr;
    void *p2 = req_alloc(f.a, 16).ptr;
    REQUIRE(p1 != nullptr);
    REQUIRE(p2 != nullptr);

    CHECK(req_free(f.a, p2, 16).err == alloc_error::none);
    CHECK(req_alloc(f.a, 16).ptr == p2);
}

TEST_CASE("fixed_buffer treats freeing an older block as a no-op") {
    fixture f;
    void *p1 = req_alloc(f.a, 16).ptr;
    void *p2 = req_alloc(f.a, 16).ptr;
    REQUIRE(p1 != nullptr);
    REQUIRE(p2 != nullptr);

    CHECK(req_free(f.a, p1, 16).err == alloc_error::none);
    CHECK(req_alloc(f.a, 16).ptr == f.buf + 32);
}

TEST_CASE("fixed_buffer never runs out when a temporary is freed every time") {
    fixture f;
    for (int i = 0; i < 1000; ++i) {
        void *p = req_alloc(f.a, 128, 16).ptr;
        REQUIRE(p != nullptr);
        REQUIRE(req_free(f.a, p, 128, 16).err == alloc_error::none);
    }
}

TEST_CASE("fixed_buffer ignores freeing null") {
    fixture f;
    CHECK(req_free(f.a, nullptr, 0).err == alloc_error::none);
}

TEST_CASE("fixed_buffer rejects pointers it does not own") {
    fixture f;
    byte other[16];
    REQUIRE(req_alloc(f.a, 16).err == alloc_error::none);

    CHECK(req_free(f.a, other, 16).err == alloc_error::invalid_pointer);
    CHECK(req_free(f.a, f.buf + 32, 16).err == alloc_error::invalid_pointer);
    CHECK(req_free(f.a, f.buf, 100).err == alloc_error::invalid_pointer);
}

TEST_CASE("fixed_buffer rejects a block that does not have its stated alignment") {
    fixture f;
    REQUIRE(req_alloc(f.a, 64).err == alloc_error::none);
    CHECK(req_free(f.a, f.buf + 1, 8, 16).err == alloc_error::invalid_pointer);
    CHECK(req_free(f.a, f.buf, 8, 3).err == alloc_error::invalid_argument);
}

TEST_CASE("fixed_buffer free_all starts over") {
    fixture f;
    void *p1 = req_alloc(f.a, 16).ptr;
    REQUIRE(req_alloc(f.a, 64).err == alloc_error::none);

    CHECK(req_free_all(f.a).err == alloc_error::none);
    CHECK(req_alloc(f.a, 16).ptr == p1);
}

TEST_CASE("fixed_buffer resize of null allocates") {
    fixture f;
    const alloc_result r = req_resize(f.a, nullptr, 0, 16);
    CHECK(r.err == alloc_error::none);
    CHECK(r.ptr == f.buf);
    CHECK(all_equal(r.ptr, 16, byte{0}));
}

TEST_CASE("fixed_buffer resize to zero frees") {
    fixture f;
    void *p = req_alloc(f.a, 16).ptr;

    const alloc_result r = req_resize(f.a, p, 16, 0);
    CHECK(r.err == alloc_error::none);
    CHECK(r.ptr == nullptr);
    CHECK(req_alloc(f.a, 16).ptr == p);
}

TEST_CASE("fixed_buffer resize to the same size keeps the block") {
    fixture f;
    void *p = req_alloc(f.a, 16).ptr;
    const alloc_result r = req_resize(f.a, p, 16, 16);
    CHECK(r.err == alloc_error::none);
    CHECK(r.ptr == p);
}

TEST_CASE("fixed_buffer grows the most recent block in place") {
    fixture f;
    void *p = req_alloc(f.a, 16).ptr;
    fill(p, 16, byte{0xAA});

    const alloc_result r = req_resize(f.a, p, 16, 48);
    REQUIRE(r.err == alloc_error::none);
    CHECK(r.ptr == p);
    CHECK(all_equal(p, 16, byte{0xAA}));
    CHECK(all_equal(static_cast<byte *>(p) + 16, 32, byte{0}));
    CHECK(req_alloc(f.a, 1).ptr == f.buf + 48);
}

TEST_CASE("fixed_buffer leaves the grown tail alone with non_zeroed") {
    fixture f;
    void *p = req_alloc(f.a, 16).ptr;

    const alloc_result r = req_resize(f.a, p, 16, 48, 1, alloc_flags::non_zeroed);
    REQUIRE(r.ptr == p);
    CHECK(all_equal(static_cast<byte *>(p) + 16, 32, dirty));
}

TEST_CASE("fixed_buffer shrinks the most recent block and gives the space back") {
    fixture f;
    void *p = req_alloc(f.a, 64).ptr;

    const alloc_result r = req_resize(f.a, p, 64, 16);
    CHECK(r.err == alloc_error::none);
    CHECK(r.ptr == p);
    CHECK(req_alloc(f.a, 1).ptr == f.buf + 16);
}

TEST_CASE("fixed_buffer shrinks an older block without moving it") {
    fixture f;
    void *p = req_alloc(f.a, 64).ptr;
    REQUIRE(req_alloc(f.a, 16).err == alloc_error::none);

    const alloc_result r = req_resize(f.a, p, 64, 16);
    CHECK(r.err == alloc_error::none);
    CHECK(r.ptr == p);
    CHECK(req_alloc(f.a, 1).ptr == f.buf + 80);
}

TEST_CASE("fixed_buffer moves an older block to grow it") {
    fixture f;
    void *p = req_alloc(f.a, 16).ptr;
    fill(p, 16, byte{0xAA});
    REQUIRE(req_alloc(f.a, 16).err == alloc_error::none);

    const alloc_result r = req_resize(f.a, p, 16, 32, 16);
    REQUIRE(r.err == alloc_error::none);
    CHECK(r.ptr == f.buf + 32);
    CHECK(all_equal(r.ptr, 16, byte{0xAA}));
    CHECK(all_equal(static_cast<byte *>(r.ptr) + 16, 16, byte{0}));
}

TEST_CASE("fixed_buffer failed resize leaves the block untouched") {
    fixture f;
    void *p = req_alloc(f.a, 16).ptr;
    fill(p, 16, byte{0xAA});

    const alloc_result r = req_resize(f.a, p, 16, 1024);
    CHECK(r.err == alloc_error::out_of_memory);
    CHECK(r.ptr == nullptr);
    CHECK(all_equal(p, 16, byte{0xAA}));
    CHECK(req_alloc(f.a, 1).ptr == f.buf + 16);
}

TEST_CASE("fixed_buffer resize_in_place grows the most recent block") {
    fixture f;
    void *p = req_alloc(f.a, 16).ptr;
    const alloc_result r = req_resize_in_place(f.a, p, 16, 32);
    CHECK(r.err == alloc_error::none);
    CHECK(r.ptr == p);
}

TEST_CASE("fixed_buffer resize_in_place refuses to move an older block") {
    fixture f;
    void *p = req_alloc(f.a, 16).ptr;
    fill(p, 16, byte{0xAA});
    REQUIRE(req_alloc(f.a, 16).err == alloc_error::none);

    const alloc_result r = req_resize_in_place(f.a, p, 16, 32);
    CHECK(r.err == alloc_error::out_of_memory);
    CHECK(r.ptr == nullptr);
    CHECK(all_equal(p, 16, byte{0xAA}));
    CHECK(req_alloc(f.a, 1).ptr == f.buf + 32);
}

TEST_CASE("fixed_buffer resize_in_place shrinks without moving") {
    fixture f;
    void *p = req_alloc(f.a, 32).ptr;
    const alloc_result r = req_resize_in_place(f.a, p, 32, 8);
    CHECK(r.err == alloc_error::none);
    CHECK(r.ptr == p);
}

TEST_CASE("fixed_buffer resize_in_place needs an existing block and a size") {
    fixture f;
    void *p = req_alloc(f.a, 16).ptr;
    CHECK(req_resize_in_place(f.a, nullptr, 0, 16).err == alloc_error::invalid_argument);
    CHECK(req_resize_in_place(f.a, p, 16, 0).err == alloc_error::invalid_argument);
}

TEST_CASE("fixed_buffer reports every mode as supported") {
    fixture f;
    alloc_features features = 0;
    const alloc_result r = call(f.a, alloc_mode::query_features, 0, 1, &features, 0, alloc_flags::none);
    REQUIRE(r.err == alloc_error::none);

    for (alloc_mode mode :
         {alloc_mode::alloc,
          alloc_mode::free,
          alloc_mode::free_all,
          alloc_mode::resize,
          alloc_mode::resize_in_place,
          alloc_mode::query_features}) {
        CHECK(has_feature(features, mode));
    }
}

TEST_CASE("fixed_buffer query_features needs somewhere to write") {
    fixture f;
    CHECK(
        call(f.a, alloc_mode::query_features, 0, 1, nullptr, 0, alloc_flags::none).err
        == alloc_error::invalid_argument);
}

TEST_CASE("fixed_buffer handles compare equal only for the same buffer") {
    alignas(16) byte buf1[16];
    alignas(16) byte buf2[16];
    fixed_buffer fb1(buf1, sizeof buf1);
    fixed_buffer fb2(buf2, sizeof buf2);

    CHECK(fb1.to_allocator() == fb1.to_allocator());
    CHECK_FALSE(fb1.to_allocator() == fb2.to_allocator());
}
