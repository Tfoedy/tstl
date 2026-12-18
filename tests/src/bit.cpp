// Note: this is AI gen
// The priority is on writing the library. The tests will be reviewed/rewritten later on (maybe), for now, this is
// alright.

#include "doctest.h"

#include <tstl/bit.hpp>

#include <limits>

using namespace tstl;

static_assert(!is_pow2(0u));
static_assert(is_pow2(1u));
static_assert(is_pow2(64u));
static_assert(!is_pow2(96u));
static_assert(is_pow2(u64{1} << 63));

static_assert(align_up(0u, 8u) == 0u);
static_assert(align_up(1u, 8u) == 8u);
static_assert(align_up(8u, 8u) == 8u);
static_assert(align_up(9u, 8u) == 16u);
static_assert(align_up(5u, 1u) == 5u);
static_assert(align_up(u8{250}, u8{4}) == u8{252});
static_assert(align_up(u64{0xFFFF'FFFF'FFFF'FFF0}, u64{16}) == u64{0xFFFF'FFFF'FFFF'FFF0});
static_assert(align_up(std::numeric_limits<u64>::max(), u64{1}) == std::numeric_limits<u64>::max());

static_assert(align_down(0u, 8u) == 0u);
static_assert(align_down(7u, 8u) == 0u);
static_assert(align_down(8u, 8u) == 8u);
static_assert(align_down(15u, 8u) == 8u);
static_assert(align_down(u8{255}, u8{16}) == u8{240});

static_assert(is_aligned(0u, 16u));
static_assert(is_aligned(32u, 16u));
static_assert(!is_aligned(33u, 16u));

static_assert(align_padding(0u, 8u) == 0u);
static_assert(align_padding(1u, 8u) == 7u);
static_assert(align_padding(8u, 8u) == 0u);
static_assert(align_padding(1012u, 8u) == 4u);
static_assert(align_padding(1001u, 16u) == 7u);
static_assert(align_padding(5u, 1u) == 0u);
static_assert(align_padding(u8{250}, u8{4}) == u8{2});

TEST_CASE("pointer alignment") {
    alignas(64) byte buf[128];
    byte *base = buf;

    CHECK(is_aligned(base, 64));
    CHECK_FALSE(is_aligned(base + 1, 64));

    CHECK(align_up(base, 64) == base);
    CHECK(align_up(base + 1, 64) == base + 64);
    CHECK(align_up(base + 64, 64) == base + 64);

    CHECK(align_down(base + 63, 64) == base);
    CHECK(align_down(base + 64, 64) == base + 64);
    CHECK(align_down(base + 70, 8) == base + 64);

    CHECK(align_padding(base, 64) == 0);
    CHECK(align_padding(base + 1, 64) == 63);
    CHECK(align_padding(base + 12, 8) == 4);
    CHECK(align_padding(base + 64, 64) == 0);
}
