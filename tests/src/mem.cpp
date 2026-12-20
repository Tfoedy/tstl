#include <tstl/mem.hpp>

#include "doctest.h"

using namespace tstl;

namespace {

bool is_sequence(const byte *buf, usize n, usize first = 0) {
    for (usize i = 0; i < n; ++i) {
        if (buf[i] != static_cast<byte>(first + i)) {
            return false;
        }
    }
    return true;
}

void fill_sequence(byte *buf, usize n) {
    for (usize i = 0; i < n; ++i) {
        buf[i] = static_cast<byte>(i);
    }
}

} // namespace

TEST_CASE("copy_bytes, set_bytes and zero_bytes touch exactly n bytes") {
    byte src[16];
    byte dst[16];
    fill_sequence(src, 16);
    set_bytes(dst, byte{0xEE}, 16);

    copy_bytes(dst, src, 8);
    CHECK(is_sequence(dst, 8));
    CHECK(dst[8] == byte{0xEE});

    zero_bytes(dst + 4, 8);
    CHECK(dst[3] == byte{3});
    CHECK(dst[4] == byte{0});
    CHECK(dst[11] == byte{0});
    CHECK(dst[12] == byte{0xEE});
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

TEST_CASE("byte operations accept null pointers when the size is zero") {
    copy_bytes(nullptr, nullptr, 0);
    move_bytes(nullptr, nullptr, 0);
    set_bytes(nullptr, byte{1}, 0);
    zero_bytes(nullptr, 0);
}

TEST_CASE("bytes_overlap") {
    byte buf[16];
    CHECK(detail::bytes_overlap(buf, buf + 4, 8));
    CHECK(detail::bytes_overlap(buf + 4, buf, 8));
    CHECK_FALSE(detail::bytes_overlap(buf, buf + 8, 8));
    CHECK_FALSE(detail::bytes_overlap(buf + 8, buf, 8));
}
