#include <tstl/view.hpp>

#include "crash.hpp"
#include "doctest.h"

#include <string>

using namespace tstl;

namespace {

struct base {
    int x;
};
struct derived : base {
    int y;
};

template <class From, class To>
constexpr bool converts = std::is_convertible_v<view<From>, view<To>>;

static_assert(converts<int, const int>);
static_assert(converts<int, volatile int>);
static_assert(converts<int *, const int *const>);
static_assert(!converts<const int, int>);
static_assert(!converts<derived, base>);
static_assert(!converts<int *, const int *>);
static_assert(!converts<int, long>);

struct node {
    view<node> children; // view of an incomplete type
};

struct container {
    int items[3] = {1, 2, 3};
    int *data() { return items; }
    const int *data() const { return items; }
    usize len() const { return 3; }
};

static_assert(std::is_convertible_v<container &, view<int>>);
static_assert(std::is_convertible_v<const container &, view<const int>>);
static_assert(!std::is_convertible_v<const container &, view<int>>);
static_assert(std::is_convertible_v<container, view<const int>>);
static_assert(!std::is_convertible_v<container, view<int>>);

constexpr int sum(view<const int> v) {
    int total = 0;
    for (int x : v) {
        total += x;
    }
    return total;
}

constexpr int numbers[] = {1, 2, 3, 4};
static_assert(sum(numbers) == 10);
static_assert(sum(slice(view{numbers}, 1, 2)) == 5 && sum(slice(view{numbers}, 2)) == 7);

} // namespace

TEST_CASE("construction from nothing, a pointer and length, and a C array") {
    view<int> empty;
    CHECK(empty.ptr == nullptr);
    CHECK(empty.len == 0);
    CHECK(empty.begin() == empty.end());

    int arr[4] = {1, 2, 3, 4};
    view<int> part{arr + 1, 2};
    CHECK(part.ptr == arr + 1);
    CHECK(part.len == 2);

    view<int> whole = arr;
    CHECK(whole.ptr == arr);
    CHECK(whole.len == 4);

    view<int> null_empty{nullptr, 0};
    CHECK(null_empty.len == 0);
}

TEST_CASE("indexing and iteration reach the viewed elements") {
    int arr[4] = {1, 2, 3, 4};
    const view<int> v = arr;
    v[1] = 20; // constness is shallow
    CHECK(arr[1] == 20);
    CHECK(sum(v) == 1 + 20 + 3 + 4);
    CHECK(v.end() - v.begin() == 4);
}

TEST_CASE("implicit conversions at call sites") {
    int arr[3] = {1, 2, 3};
    view<int> v = arr;
    container c;
    const container cc;

    CHECK(sum(arr) == 6);
    CHECK(sum(v) == 6);
    CHECK(sum({arr, 2}) == 3);
    CHECK(sum(c) == 6);
    CHECK(sum(cc) == 6);
    CHECK(sum(container{}) == 6);

    view<const int> from_container = c;
    CHECK(from_container.ptr == c.items);
    CHECK(from_container.len == 3);
}

TEST_CASE("class template argument deduction") {
    int arr[2] = {};
    container c;
    const container cc;

    view a{arr};
    view b{c};
    view d{cc};
    static_assert(std::is_same_v<decltype(a), view<int>>);
    static_assert(std::is_same_v<decltype(b), view<int>>);
    static_assert(std::is_same_v<decltype(d), view<const int>>);
    CHECK(b.ptr == c.items);
}

TEST_CASE("slice takes a part of a view") {
    int arr[4] = {1, 2, 3, 4};
    const view<int> v = arr;

    const view<int> middle = slice(v, 1, 2);
    CHECK(middle.ptr == arr + 1);
    CHECK(middle.len == 2);

    CHECK(slice(v, 0, 4).len == 4);
    CHECK(slice(v, 3).ptr == arr + 3);
    CHECK(slice(v, 3).len == 1);
    CHECK(slice(v, 4).len == 0);
    CHECK(slice(v, 4, 0).len == 0);
    CHECK(slice(view<int>{}, 0).len == 0);
}

#if !TSTL_OS_WINDOWS && TSTL_DEBUG
TEST_CASE("a slice out of range asserts") {
    constexpr usize huge = static_cast<usize>(-1);
    static int arr[4] = {};
    CHECK(stderr_of_abort([] { (void)slice(view{arr}, 5); }).find("slice out of range") != std::string::npos);
    CHECK(stderr_of_abort([] { (void)slice(view{arr}, 5, 0); }).find("slice out of range") != std::string::npos);
    CHECK(stderr_of_abort([] { (void)slice(view{arr}, 2, 3); }).find("slice out of range") != std::string::npos);
    CHECK(stderr_of_abort([] { (void)slice(view{arr}, 1, huge); }).find("slice out of range") != std::string::npos);
}
#endif
