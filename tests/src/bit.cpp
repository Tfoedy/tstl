#include <tstl/bit.hpp>

#include "doctest.h"

#include <limits>

using namespace tstl;

static_assert(!is_pow2(0) && is_pow2(1) && is_pow2(64) && !is_pow2(96) && is_pow2(usize{1} << 63));
static_assert(align_up(0, 8) == 0 && align_up(1, 8) == 8 && align_up(8, 8) == 8);
static_assert(align_up(std::numeric_limits<usize>::max(), 1) == std::numeric_limits<usize>::max());
static_assert(align_down(7, 8) == 0 && align_down(15, 8) == 8);

TEST_CASE("pointer alignment") {
    alignas(64) byte buf[128];
    byte *base = buf;

    CHECK(is_aligned(base, 64));
    CHECK_FALSE(is_aligned(base + 1, 64));
    CHECK(align_padding(base + 1, 64) == 63);
    CHECK(align_padding(base + 64, 64) == 0);
}
