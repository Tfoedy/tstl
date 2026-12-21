#include <tstl/allocator.hpp>
#include <tstl/bit.hpp>
#include <tstl/counting_allocator.hpp>
#include <tstl/failing_allocator.hpp>
#include <tstl/fixed_buffer.hpp>
#include <tstl/mem.hpp>

#include "doctest.h"

using namespace tstl;

namespace {

constexpr byte dirty{0xCD};
constexpr byte kept{0xAA};
constexpr auto ok = alloc_error::none;
constexpr auto oom = alloc_error::out_of_memory;
constexpr auto bad_arg = alloc_error::invalid_argument;

bool failed_with(alloc_result r, alloc_error err) {
    return r.err == err && r.ptr == nullptr;
}

bool ok_null(alloc_result r) {
    return r.err == ok && r.ptr == nullptr;
}

byte *dirtied(byte *p, usize n) {
    set_bytes(p, dirty, n);
    return p;
}

struct fixed_buffer_fixture {
    alignas(64) byte storage[16384];
    fixed_buffer buffer{dirtied(storage, sizeof storage) + 1, sizeof storage - 1};

    static constexpr usize too_big = sizeof storage;

    allocator get() noexcept { return buffer.to_allocator(); }
};

struct counting_fixture {
    fixed_buffer_fixture inner;
    counting_allocator counting{inner.get()};

    static constexpr usize too_big = fixed_buffer_fixture::too_big;

    allocator get() noexcept { return counting.to_allocator(); }
};

struct failing_fixture {
    fixed_buffer_fixture inner;
    failing_allocator failing{inner.get()};

    static constexpr usize too_big = fixed_buffer_fixture::too_big;

    allocator get() noexcept { return failing.to_allocator(); }
};

#define CONTRACT_FIXTURES fixed_buffer_fixture, counting_fixture, failing_fixture

template <class F>
struct contract {
    F fixture;
    allocator a = fixture.get();

    static alloc_request junk(alloc_mode mode) {
        return {
            mode,
            alloc_flags::non_zeroed,
            0xDEAD,
            3,
            reinterpret_cast<void *>(uptr{0xBAD0}),
            0xBEEF,
            std::source_location::current()};
    }

    TSTL_NO_INLINE alloc_result request(const alloc_request &req) { return a.procedure(a.data, req); }

    alloc_result alloc(usize size, usize align = 1, alloc_flags flags = alloc_flags::none) {
        alloc_request req = junk(alloc_mode::alloc);
        req.size = size;
        req.alignment = align;
        req.flags = flags;
        return request(req);
    }
    alloc_result free(void *p, usize size, usize align = 1) {
        alloc_request req = junk(alloc_mode::free);
        req.old_ptr = p;
        req.old_size = size;
        req.alignment = align;
        return request(req);
    }
    alloc_result free_all() { return request(junk(alloc_mode::free_all)); }
    alloc_result resize_as(
        alloc_mode mode,
        void *p,
        usize old_size,
        usize size,
        usize align,
        alloc_flags flags = alloc_flags::none) {
        alloc_request req = junk(mode);
        req.old_ptr = p;
        req.old_size = old_size;
        req.size = size;
        req.alignment = align;
        req.flags = flags;
        return request(req);
    }
    alloc_result resize(void *p, usize old_size, usize size, usize align = 1, alloc_flags flags = alloc_flags::none) {
        return resize_as(alloc_mode::resize, p, old_size, size, align, flags);
    }
    alloc_result resize_in_place(void *p, usize old_size, usize size, usize align = 1) {
        return resize_as(alloc_mode::resize_in_place, p, old_size, size, align);
    }
    alloc_result query(void *out) {
        alloc_request req = junk(alloc_mode::query_features);
        req.old_ptr = out;
        return request(req);
    }

    alloc_features features() {
        alloc_features out = 0;
        REQUIRE(ok_null(query(&out)));
        return out;
    }
    bool supports(alloc_mode mode) { return has_feature(features(), mode); }

    void *block(usize size, byte value, usize align = 1) {
        const alloc_result r = alloc(size, align);
        REQUIRE(r.err == ok);
        set_bytes(r.ptr, value, size);
        return r.ptr;
    }
};

bool filled(const void *p, usize n, byte value) {
    for (usize i = 0; i < n; ++i) {
        if (static_cast<const byte *>(p)[i] != value) {
            return false;
        }
    }
    return true;
}

const byte *at(const void *p, usize offset) {
    return static_cast<const byte *>(p) + offset;
}

} // namespace

TEST_CASE_TEMPLATE("query_features of null is invalid_argument", F, CONTRACT_FIXTURES) {
    contract<F> c;
    CHECK(failed_with(c.query(nullptr), bad_arg));
}

TEST_CASE_TEMPLATE("query_features always reports itself", F, CONTRACT_FIXTURES) {
    contract<F> c;
    CHECK(has_feature(c.features(), alloc_mode::query_features));
}

TEST_CASE_TEMPLATE("a mode that is not reported is mode_unsupported and changes nothing", F, CONTRACT_FIXTURES) {
    contract<F> c;
    const alloc_features features = c.features();
    void *p = has_feature(features, alloc_mode::alloc) ? c.block(16, kept) : nullptr;

    for (u32 m = 0; m <= static_cast<u32>(alloc_mode::query_features); ++m) {
        const auto mode = static_cast<alloc_mode>(m);
        if (has_feature(features, mode)) {
            continue;
        }
        CAPTURE(m);
        CHECK(failed_with(c.resize_as(mode, p, 16, 16, 1), alloc_error::mode_unsupported));
        if (p != nullptr) {
            CHECK(filled(p, 16, kept));
        }
    }
}

TEST_CASE_TEMPLATE("alloc of size zero is null without error", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc)) {
        return;
    }
    const alloc_result r = c.alloc(0);
    CHECK(ok_null(r));
}

TEST_CASE_TEMPLATE("alloc honours every power-of-two alignment", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc)) {
        return;
    }
    for (usize align = 1; align <= 1024; align *= 2) {
        CAPTURE(align);
        const alloc_result r = c.alloc(3, align);
        REQUIRE(r.err == ok);
        CHECK(r.ptr != nullptr);
        CHECK(is_aligned(r.ptr, align));
    }
}

TEST_CASE_TEMPLATE("live blocks do not overlap", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc)) {
        return;
    }
    constexpr usize sizes[] = {1, 7, 16, 33, 64, 100, 128, 255};
    void *blocks[sizeof sizes / sizeof sizes[0]];

    for (usize i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        blocks[i] = c.block(sizes[i], static_cast<byte>(i + 1), usize{1} << (i % 7));
    }
    for (usize i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        CAPTURE(i);
        CHECK(filled(blocks[i], sizes[i], static_cast<byte>(i + 1)));
    }
}

TEST_CASE_TEMPLATE("new memory from alloc is zeroed", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc)) {
        return;
    }
    CHECK(filled(c.alloc(64).ptr, 64, byte{0}));

    if (c.supports(alloc_mode::free)) {
        void *p = c.alloc(64, 1, alloc_flags::non_zeroed).ptr;
        REQUIRE(p != nullptr);
        set_bytes(p, kept, 64);
        REQUIRE(ok_null(c.free(p, 64)));
        CHECK(filled(c.alloc(64).ptr, 64, byte{0}));
    }
}

TEST_CASE_TEMPLATE("an alignment that is not a power of two is invalid_argument", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc)) {
        return;
    }
    void *p = c.block(32, kept);

    for (usize align : {usize{0}, usize{3}, usize{12}}) {
        CAPTURE(align);
        CHECK(failed_with(c.alloc(8, align), bad_arg));
        if (c.supports(alloc_mode::free)) {
            CHECK(failed_with(c.free(p, 32, align), bad_arg));
        }
        if (c.supports(alloc_mode::resize)) {
            CHECK(failed_with(c.resize(p, 32, 64, align), bad_arg));
            CHECK(failed_with(c.resize(p, 32, 16, align), bad_arg));
        }
        if (c.supports(alloc_mode::resize_in_place)) {
            CHECK(failed_with(c.resize_in_place(p, 32, 64, align), bad_arg));
            CHECK(failed_with(c.resize_in_place(p, 32, 16, align), bad_arg));
        }
        CHECK(filled(p, 32, kept));
    }
    if (c.supports(alloc_mode::free)) {
        CHECK(ok_null(c.free(p, 32)));
    }
}

TEST_CASE_TEMPLATE("an alloc that cannot be met is out_of_memory and changes nothing", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc)) {
        return;
    }
    void *p = c.block(32, kept);

    CHECK(failed_with(c.alloc(F::too_big), oom));
    CHECK(filled(p, 32, kept));
    CHECK(c.alloc(32).err == ok);
    if (c.supports(alloc_mode::resize)) {
        const alloc_result grown = c.resize(p, 32, 64);
        REQUIRE(grown.err == ok);
        CHECK(filled(grown.ptr, 32, kept));
    }
}

TEST_CASE_TEMPLATE("free of null is a no-op", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::free)) {
        return;
    }
    const alloc_result r = c.free(nullptr, 0);
    CHECK(ok_null(r));
}

TEST_CASE_TEMPLATE("free accepts any live block, in any order", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc) || !c.supports(alloc_mode::free)) {
        return;
    }
    void *a = c.block(16, byte{1});
    void *b = c.block(48, byte{2}, 16);
    void *d = c.block(8, byte{3});

    CHECK(ok_null(c.free(b, 48, 16)));
    CHECK(filled(a, 16, byte{1}));
    CHECK(filled(d, 8, byte{3}));
    CHECK(ok_null(c.free(a, 16)));
    CHECK(filled(d, 8, byte{3}));
    CHECK(ok_null(c.free(d, 8)));
}

TEST_CASE_TEMPLATE("free_all succeeds and the allocator stays usable", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::free_all)) {
        return;
    }
    CHECK(ok_null(c.free_all()));
    if (!c.supports(alloc_mode::alloc)) {
        return;
    }
    c.block(64, kept);
    c.block(128, kept, 64);
    CHECK(ok_null(c.free_all()));
    CHECK(filled(c.alloc(64).ptr, 64, byte{0}));
}

TEST_CASE_TEMPLATE("resize of null behaves as alloc", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::resize)) {
        return;
    }
    const alloc_result fresh = c.resize(nullptr, 0, 48, 64);
    REQUIRE(fresh.err == ok);
    CHECK(is_aligned(fresh.ptr, 64));
    CHECK(filled(fresh.ptr, 48, byte{0}));

    const alloc_result empty = c.resize(nullptr, 0, 0);
    CHECK(ok_null(empty));
}

TEST_CASE_TEMPLATE("resize to zero frees the block and returns null", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc) || !c.supports(alloc_mode::resize)) {
        return;
    }
    void *p = c.block(32, kept);
    const alloc_result r = c.resize(p, 32, 0);
    CHECK(ok_null(r));
}

TEST_CASE_TEMPLATE("resize keeps the old bytes and zeroes the new ones", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc) || !c.supports(alloc_mode::resize)) {
        return;
    }
    void *older = c.block(32, kept, 16);
    void *newest = c.block(32, kept, 16);

    for (void *p : {newest, older}) {
        const alloc_result grown = c.resize(p, 32, 96, 16);
        REQUIRE(grown.err == ok);
        CHECK(is_aligned(grown.ptr, 16));
        CHECK(filled(grown.ptr, 32, kept));
        CHECK(filled(at(grown.ptr, 32), 64, byte{0}));

        const alloc_result shrunk = c.resize(grown.ptr, 96, 8, 16);
        REQUIRE(shrunk.err == ok);
        CHECK(is_aligned(shrunk.ptr, 16));
        CHECK(filled(shrunk.ptr, 8, kept));
    }
}

TEST_CASE_TEMPLATE("resize with non_zeroed still keeps the old bytes", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc) || !c.supports(alloc_mode::resize)) {
        return;
    }
    void *older = c.block(32, kept);
    void *newest = c.block(32, kept);

    for (void *p : {newest, older}) {
        const alloc_result grown = c.resize(p, 32, 96, 1, alloc_flags::non_zeroed);
        REQUIRE(grown.err == ok);
        CHECK(filled(grown.ptr, 32, kept));
    }
}

TEST_CASE_TEMPLATE("a failed resize leaves the old block valid and unchanged", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc) || !c.supports(alloc_mode::resize)) {
        return;
    }
    void *older = c.block(32, kept);
    void *newest = c.block(32, kept);

    for (void *p : {newest, older}) {
        CHECK(failed_with(c.resize(p, 32, F::too_big), oom));
        CHECK(filled(p, 32, kept));
        const alloc_result grown = c.resize(p, 32, 64);
        REQUIRE(grown.err == ok);
        CHECK(filled(grown.ptr, 32, kept));
    }
}

TEST_CASE_TEMPLATE("resize_in_place of null or to zero is invalid_argument", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::resize_in_place)) {
        return;
    }
    CHECK(failed_with(c.resize_in_place(nullptr, 0, 16), bad_arg));
    if (c.supports(alloc_mode::alloc)) {
        void *p = c.block(16, kept);
        CHECK(failed_with(c.resize_in_place(p, 16, 0), bad_arg));
        CHECK(filled(p, 16, kept));
    }
}

TEST_CASE_TEMPLATE("resize_in_place keeps the address or fails with out_of_memory", F, CONTRACT_FIXTURES) {
    contract<F> c;
    if (!c.supports(alloc_mode::alloc) || !c.supports(alloc_mode::resize_in_place)) {
        return;
    }
    void *older = c.block(32, kept);
    void *newest = c.block(32, kept);

    for (void *p : {newest, older}) {
        usize size = 32;
        for (usize target : {usize{64}, usize{16}, usize{48}}) {
            CAPTURE(target);
            const alloc_result r = c.resize_in_place(p, size, target);
            if (r.err == ok) {
                CHECK(r.ptr == p);
                CHECK(filled(p, size < target ? size : target, kept));
                if (target > size) {
                    CHECK(filled(at(p, size), target - size, byte{0}));
                    set_bytes(p, kept, target);
                }
                size = target;
            } else {
                CHECK(failed_with(r, oom));
                CHECK(filled(p, size, kept));
            }
        }
        CHECK(failed_with(c.resize_in_place(p, size, F::too_big), oom));
    }
}
