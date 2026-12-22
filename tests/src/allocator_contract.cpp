#include <tstl/alloc.hpp>
#include <tstl/bit.hpp>
#include <tstl/counting_allocator.hpp>
#include <tstl/failing_allocator.hpp>
#include <tstl/fixed_buffer.hpp>
#include <tstl/mem.hpp>

#include "doctest.h"
#include "support.hpp"

#include <initializer_list>
#include <vector>

using namespace tstl;

namespace {

bool failed_with(alloc_result r, alloc_error err) {
    return r.err == err && r.ptr == nullptr;
}

bool ok_null(alloc_result r) {
    return r.err == ok && r.ptr == nullptr;
}

struct fixed_buffer_fixture {
    alignas(64) byte storage[16384];
    fixed_buffer buffer{view{dirtied(storage, sizeof storage) + 1, sizeof storage - 1}};

    static constexpr usize too_big = sizeof storage;

    allocator get() noexcept { return buffer.to_allocator(); }
    const void *root() const noexcept { return &buffer; }
};

struct counting_fixture {
    fixed_buffer_fixture inner;
    counting_allocator counting{inner.get()};

    static constexpr usize too_big = fixed_buffer_fixture::too_big;

    allocator get() noexcept { return counting.to_allocator(); }
    const void *root() const noexcept { return inner.root(); }
};

struct failing_fixture {
    fixed_buffer_fixture inner;
    failing_allocator failing{inner.get()};

    static constexpr usize too_big = fixed_buffer_fixture::too_big;

    allocator get() noexcept { return failing.to_allocator(); }
    const void *root() const noexcept { return inner.root(); }
};

#define CONTRACT_FIXTURES fixed_buffer_fixture, counting_fixture, failing_fixture

struct live_block {
    void *ptr;
    usize size;
    usize alignment;
};

template <class F>
struct contract {
    F fixture;
    allocator a = fixture.get();
    std::vector<live_block> live;

    contract() = default;
    contract(const contract &) = delete;
    contract &operator=(const contract &) = delete;

    ~contract() {
        const std::vector<live_block> left = live;
        for (const live_block &b : left) {
            CHECK(ok_null(free(b.ptr, b.size, b.alignment)));
        }
    }

    alloc_result track(alloc_result r, void *old, usize size, usize align) {
        if (r.err == ok) {
            std::erase_if(live, [&](const live_block &b) { return b.ptr == old; });
            if (r.ptr != nullptr) {
                live.push_back({r.ptr, size, align});
            }
        }
        return r;
    }

    alloc_result alloc(usize size, usize align = 1, alloc_init init = alloc_init::zeroed) {
        return track(try_alloc_bytes(size, align, a, init), nullptr, size, align);
    }
    alloc_result free(void *p, usize size, usize align = 1) {
        const alloc_request req{.mode = alloc_mode::free, .alignment = align, .old_ptr = p, .old_size = size};
        return track(request(a, req), p, 0, align);
    }
    alloc_result resize(void *p, usize old_size, usize size, usize align = 1, alloc_init init = alloc_init::zeroed) {
        return track(try_resize_bytes(p, old_size, size, align, a, init), p, size, align);
    }
    alloc_result resize_in_place(void *p, usize old_size, usize size) {
        const alloc_request req{.mode = alloc_mode::resize_in_place, .size = size, .old_ptr = p, .old_size = old_size};
        return track(request(a, req), p, size, 1);
    }
    alloc_result free_all() {
        const alloc_result r = request(a, {.mode = alloc_mode::free_all});
        if (r.err == ok) {
            live.clear();
        }
        return r;
    }

    void *block(usize size, byte value, usize align = 1) {
        const alloc_result r = alloc(size, align);
        REQUIRE(r.err == ok);
        set_bytes(r.ptr, value, size);
        return r.ptr;
    }
};

const byte *at(const void *p, usize offset) {
    return static_cast<const byte *>(p) + offset;
}

} // namespace

TEST_CASE_TEMPLATE("root is the instance the memory comes from", F, CONTRACT_FIXTURES) {
    contract<F> c;
    CHECK(root(c.a) == c.fixture.root());
}

TEST_CASE_TEMPLATE("an unknown mode is mode_unsupported and changes nothing", F, CONTRACT_FIXTURES) {
    contract<F> c;
    void *p = c.block(16, kept);

    const alloc_request unknown{.mode = static_cast<alloc_mode>(200), .size = 16, .old_ptr = p, .old_size = 16};
    CHECK(failed_with(request(c.a, unknown), alloc_error::mode_unsupported));
    CHECK(filled(p, 16, kept));
}

TEST_CASE_TEMPLATE("alloc honours every power-of-two alignment", F, CONTRACT_FIXTURES) {
    contract<F> c;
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
    CHECK(filled(c.alloc(64).ptr, 64, byte{0}));

    void *p = c.alloc(64, 1, alloc_init::uninitialized).ptr;
    REQUIRE(p != nullptr);
    set_bytes(p, kept, 64);
    REQUIRE(ok_null(c.free(p, 64)));
    CHECK(filled(c.alloc(64).ptr, 64, byte{0}));
}

TEST_CASE_TEMPLATE("an alloc that cannot be met is out_of_memory and changes nothing", F, CONTRACT_FIXTURES) {
    contract<F> c;
    void *p = c.block(32, kept);

    CHECK(failed_with(c.alloc(F::too_big), oom));
    CHECK(filled(p, 32, kept));
    CHECK(c.alloc(32).err == ok);
    const alloc_result grown = c.resize(p, 32, 64);
    REQUIRE(grown.err == ok);
    CHECK(filled(grown.ptr, 32, kept));
}

TEST_CASE_TEMPLATE("free accepts any live block, in any order", F, CONTRACT_FIXTURES) {
    contract<F> c;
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

TEST_CASE_TEMPLATE("free_all is unsupported, or succeeds and the allocator stays usable", F, CONTRACT_FIXTURES) {
    contract<F> c;
    void *p = c.block(64, kept);
    const alloc_result r = c.free_all();
    if (r.err != ok) {
        CHECK(failed_with(r, alloc_error::mode_unsupported));
        CHECK(filled(p, 64, kept));
        return;
    }
    CHECK(r.ptr == nullptr);
    c.block(64, kept);
    c.block(128, kept, 64);
    CHECK(ok_null(c.free_all()));
    CHECK(filled(c.alloc(64).ptr, 64, byte{0}));
}

TEST_CASE_TEMPLATE("resize keeps the old bytes and zeroes the new ones", F, CONTRACT_FIXTURES) {
    contract<F> c;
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

TEST_CASE_TEMPLATE("resize keeps the alignment of over-aligned blocks", F, CONTRACT_FIXTURES) {
    contract<F> c;
    void *blocks[8];
    for (usize i = 0; i < 8; ++i) {
        blocks[i] = c.block(32, static_cast<byte>(i + 1), 64);
    }
    usize old_size = 32;
    for (usize size : {usize{100}, usize{600}}) {
        for (usize i = 0; i < 8; ++i) {
            CAPTURE(i);
            CAPTURE(size);
            const alloc_result grown = c.resize(blocks[i], old_size, size, 64);
            REQUIRE(grown.err == ok);
            CHECK(is_aligned(grown.ptr, 64));
            CHECK(filled(grown.ptr, old_size, static_cast<byte>(i + 1)));
            CHECK(filled(at(grown.ptr, old_size), size - old_size, byte{0}));
            blocks[i] = grown.ptr;
            set_bytes(blocks[i], static_cast<byte>(i + 1), size);
        }
        old_size = size;
    }
    for (usize i = 0; i < 8; ++i) {
        CAPTURE(i);
        CHECK(filled(blocks[i], 600, static_cast<byte>(i + 1)));
    }
}

TEST_CASE_TEMPLATE("resize with uninitialized still keeps the old bytes", F, CONTRACT_FIXTURES) {
    contract<F> c;
    void *older = c.block(32, kept);
    void *newest = c.block(32, kept);

    for (void *p : {newest, older}) {
        const alloc_result grown = c.resize(p, 32, 96, 1, alloc_init::uninitialized);
        REQUIRE(grown.err == ok);
        CHECK(filled(grown.ptr, 32, kept));
    }
}

TEST_CASE_TEMPLATE("a failed resize leaves the old block valid and unchanged", F, CONTRACT_FIXTURES) {
    contract<F> c;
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

TEST_CASE_TEMPLATE("resize_in_place keeps the address or fails with out_of_memory", F, CONTRACT_FIXTURES) {
    contract<F> c;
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
