// Note: this is AI gen
// The priority is on writing the library. The tests will be reviewed/rewritten later on (maybe), for now, this is
// alright.

#include "doctest.h"

#include <tstl/utility.hpp>

using namespace tstl;

static_assert(min(1, 2) == 1);
static_assert(min(2, 1) == 1);
static_assert(max(1, 2) == 2);
static_assert(max(2, 1) == 2);

static_assert(clamp(5, 0, 10) == 5);
static_assert(clamp(-5, 0, 10) == 0);
static_assert(clamp(15, 0, 10) == 10);
static_assert(clamp(0, 0, 10) == 0);
static_assert(clamp(10, 0, 10) == 10);
static_assert(clamp(3, 3, 3) == 3);

TEST_CASE("TSTL_DEFER runs at scope exit") {
    int n = 0;
    {
        TSTL_DEFER { n = 1; };
        CHECK(n == 0);
    }
    CHECK(n == 1);
}

TEST_CASE("TSTL_DEFER runs in reverse order") {
    int order[2] = {};
    int i = 0;
    {
        TSTL_DEFER { order[i++] = 1; };
        TSTL_DEFER { order[i++] = 2; };
    }
    CHECK(order[0] == 2);
    CHECK(order[1] == 1);
}

TEST_CASE("TSTL_DEFER runs on early return") {
    int n = 0;
    auto fn = [&](bool early) {
        TSTL_DEFER { ++n; };
        if (early) {
            return;
        }
        n += 10;
    };
    fn(true);
    CHECK(n == 1);
    fn(false);
    CHECK(n == 12);
}
