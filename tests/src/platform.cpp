#include <tstl/platform.hpp>

#include "doctest.h"

#if TSTL_ASAN
extern "C" int __asan_address_is_poisoned(void const volatile *addr);

TEST_CASE("ASan poisoning") {
    alignas(8) static char buf[16];
    TSTL_ASAN_POISON(buf, sizeof buf);
    CHECK(__asan_address_is_poisoned(buf));
    TSTL_ASAN_UNPOISON(buf, sizeof buf);
    CHECK_FALSE(__asan_address_is_poisoned(buf));
}
#endif
