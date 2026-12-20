#include <tstl/utility.hpp>

#include "doctest.h"

using namespace tstl;

static_assert(min(1, 2) == 1 && min(2, 1) == 1);
static_assert(max(1, 2) == 2 && max(2, 1) == 2);
static_assert(clamp(5, 0, 10) == 5 && clamp(-5, 0, 10) == 0 && clamp(15, 0, 10) == 10);
static_assert(clamp(3, 3, 3) == 3);

TEST_CASE("TSTL_DEFER runs at scope exit, in reverse order") {
    int order[2] = {};
    int i = 0;
    {
        TSTL_DEFER {
            order[i++] = 1;
        };
        TSTL_DEFER {
            order[i++] = 2;
        };
        CHECK(i == 0);
    }
    CHECK(order[0] == 2);
    CHECK(order[1] == 1);
}

TEST_CASE("TSTL_DEFER runs on early return") {
    int n = 0;
    auto fn = [&](bool early) {
        TSTL_DEFER {
            ++n;
        };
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
