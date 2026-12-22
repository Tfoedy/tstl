#include <tstl/allocator.hpp>

#include "crash.hpp"
#include "doctest.h"
#include "support.hpp"

#include <limits>
#include <string>

using namespace tstl;

namespace {

struct recorder {
    alloc_request last;
    int calls = 0;

    allocator get() { return {&procedure, this}; }

    static alloc_result procedure(void *data, const alloc_request &req) noexcept {
        auto &self = *static_cast<recorder *>(data);
        self.last = req;
        ++self.calls;
        return {};
    }
};

int block;

} // namespace

TEST_CASE("request answers null and zero without calling the procedure") {
    recorder r;
    CHECK(request(r.get(), {.mode = alloc_mode::alloc}).err == ok);
    CHECK(request(r.get(), {.mode = alloc_mode::free, .old_size = 8}).err == ok);
    CHECK(request(r.get(), {.mode = alloc_mode::resize}).err == ok);
    CHECK(request(r.get(), {.mode = alloc_mode::resize_in_place, .size = 8}).err == oom);
    CHECK(request(r.get(), {.mode = alloc_mode::resize_in_place, .old_ptr = &block, .old_size = 4}).err == oom);
    CHECK(r.calls == 0);
}

TEST_CASE("request refuses a size above PTRDIFF_MAX without calling the procedure") {
    constexpr usize largest = static_cast<usize>(std::numeric_limits<isize>::max());
    recorder r;
    for (alloc_mode mode : {alloc_mode::alloc, alloc_mode::resize, alloc_mode::resize_in_place}) {
        CHECK(request(r.get(), {.mode = mode, .size = largest + 1, .old_ptr = &block, .old_size = 4}).err == oom);
    }
    CHECK(r.calls == 0);
    CHECK(request(r.get(), {.mode = alloc_mode::alloc, .size = largest}).err == ok);
    CHECK(r.calls == 1);
}

TEST_CASE("resize of null reaches the procedure as alloc and resize to zero as free") {
    recorder r;
    CHECK(request(r.get(), {.mode = alloc_mode::resize, .size = 8, .alignment = 4}).err == ok);
    CHECK(r.last.mode == alloc_mode::alloc);
    CHECK(r.last.size == 8);
    CHECK(r.last.alignment == 4);

    CHECK(request(r.get(), {.mode = alloc_mode::resize, .old_ptr = &block, .old_size = 4}).err == ok);
    CHECK(r.last.mode == alloc_mode::free);
    CHECK(r.last.old_ptr == &block);
    CHECK(r.last.old_size == 4);
}

#if !TSTL_OS_WINDOWS && TSTL_DEBUG
TEST_CASE("request asserts on a missing procedure and on a bad alignment") {
    CHECK(stderr_of_abort([] { (void)request({}, {}); }).find("allocator has no procedure") != std::string::npos);
    for (usize alignment : {usize{0}, usize{3}, usize{12}}) {
        CAPTURE(alignment);
        const int line = __LINE__ + 3;
        const std::string out = stderr_of_abort([=] {
            recorder r;
            (void)request(r.get(), {.size = 8, .alignment = alignment});
        });
        CHECK(out.find("alignment must be a power of two") != std::string::npos);
        CHECK(out.find("allocator.cpp:" + std::to_string(line)) != std::string::npos);
    }
}
#endif
