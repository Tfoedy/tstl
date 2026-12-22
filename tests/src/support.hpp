#pragma once
#include <tstl/allocator.hpp>
#include <tstl/mem.hpp>
#include <tstl/types.hpp>

inline constexpr tstl::byte dirty{0xCD};
inline constexpr tstl::byte kept{0xAA};
inline constexpr auto ok = tstl::alloc_error::none;
inline constexpr auto oom = tstl::alloc_error::out_of_memory;

inline tstl::byte *dirtied(tstl::byte *p, tstl::usize n) {
    tstl::set_bytes(p, dirty, n);
    return p;
}

inline bool filled(const void *p, tstl::usize n, tstl::byte value) {
    for (tstl::usize i = 0; i < n; ++i) {
        if (static_cast<const tstl::byte *>(p)[i] != value) {
            return false;
        }
    }
    return true;
}
