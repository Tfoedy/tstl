// Note: this is AI gen
// The priority is on writing the library. The tests will be reviewed/rewritten later on (maybe), for now, this is
// alright.

#include "doctest.h"

#include <tstl/mem.hpp>

using namespace tstl;

namespace {

void fill_sequence(byte *p, usize n) {
    for (usize i = 0; i < n; ++i) {
        p[i] = static_cast<byte>(i);
    }
}

bool is_sequence(const byte *p, usize n, usize first = 0) {
    for (usize i = 0; i < n; ++i) {
        if (p[i] != static_cast<byte>(first + i)) {
            return false;
        }
    }
    return true;
}

bool all_equal(const byte *p, usize n, byte value) {
    for (usize i = 0; i < n; ++i) {
        if (p[i] != value) {
            return false;
        }
    }
    return true;
}

} // namespace

TEST_CASE("copy_bytes copies exactly n bytes") {
    byte src[16];
    byte dst[16];
    fill_sequence(src, 16);
    set_bytes(dst, byte{0xEE}, 16);

    copy_bytes(dst, src, 8);
    CHECK(is_sequence(dst, 8));
    CHECK(all_equal(dst + 8, 8, byte{0xEE}));
}

TEST_CASE("move_bytes handles overlap in both directions") {
    byte buf[16];

    fill_sequence(buf, 16);
    move_bytes(buf + 4, buf, 8);
    CHECK(is_sequence(buf, 4));
    CHECK(is_sequence(buf + 4, 8));

    fill_sequence(buf, 16);
    move_bytes(buf, buf + 4, 8);
    CHECK(is_sequence(buf, 8, 4));
}

TEST_CASE("set_bytes and zero_bytes fill exactly n bytes") {
    byte buf[16];
    set_bytes(buf, byte{0xAB}, 16);
    CHECK(all_equal(buf, 16, byte{0xAB}));

    zero_bytes(buf + 4, 8);
    CHECK(all_equal(buf, 4, byte{0xAB}));
    CHECK(all_equal(buf + 4, 8, byte{0}));
    CHECK(all_equal(buf + 12, 4, byte{0xAB}));
}

TEST_CASE("byte operations accept null pointers when the size is zero") {
    byte buf[4] = {};
    copy_bytes(nullptr, nullptr, 0);
    move_bytes(nullptr, nullptr, 0);
    set_bytes(nullptr, byte{1}, 0);
    zero_bytes(nullptr, 0);
    copy_bytes(buf, nullptr, 0);
    CHECK(all_equal(buf, 4, byte{0}));
}

TEST_CASE("overlap detection") {
    byte buf[16];
    CHECK(detail::bytes_overlap(buf, buf + 4, 8));
    CHECK(detail::bytes_overlap(buf + 4, buf, 8));
    CHECK(detail::bytes_overlap(buf, buf, 1));
    CHECK_FALSE(detail::bytes_overlap(buf, buf + 8, 8));
    CHECK_FALSE(detail::bytes_overlap(buf + 8, buf, 8));
}
