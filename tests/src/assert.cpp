#include <tstl/assert.hpp>

#include "crash.hpp"
#include "doctest.h"

#include <string>

TEST_CASE("TSTL_ASSERT evaluates only when enabled") {
    int n = 0;
    TSTL_ASSERT(++n > 0);
    CHECK(n == TSTL_DEBUG);
}

#if !TSTL_OS_WINDOWS
TEST_CASE("panic reports the message and caller's line") {
    const int line = __LINE__ + 1;
    const std::string out = stderr_of_abort([] { tstl::panic("boom"); });
    CHECK(out.find("panic: boom") != std::string::npos);
    CHECK(out.find("assert.cpp:" + std::to_string(line)) != std::string::npos);
}

# if TSTL_DEBUG
TEST_CASE("failed asserts report the expression, message and caller's line") {
    const int line = __LINE__ + 1;
    const std::string out = stderr_of_abort([] { TSTL_ASSERT(1 + 1 == 3, "math"); });
    CHECK(out.find("assertion failed: (1 + 1 == 3) math") != std::string::npos);
    CHECK(out.find("assert.cpp:" + std::to_string(line)) != std::string::npos);
    CHECK(stderr_of_abort([] { TSTL_ASSERT(false); }).find("assertion failed: (false)") != std::string::npos);
}
# endif
#endif
