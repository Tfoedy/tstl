// @file memory_1211226.cpp
// @brief This is for showcasing the current stage of the project

#include <tstl/allocator.hpp>
#include <tstl/fixed_buffer.hpp>
#include <tstl/types.hpp>
#include <tstl/view.hpp>

#include <cstdio>

int main() {
    // A fixed_buffer hands out memory from a buffer it is provided.
    alignas(16) tstl::byte storage[1024];
    tstl::fixed_buffer buffer{storage, sizeof storage};

    const tstl::allocator a = buffer.to_allocator();

    // Typed allocation returns a view: a pointer and a length. Memory comes back zeroed.
    tstl::view<int> numbers = tstl::alloc<int>(4, a);
    for (tstl::usize i = 0; i < numbers.len; ++i) {
        numbers[i] = static_cast<int>(i * 10);
    }

    // Growing keeps the existing elements and zeroes the new ones.
    numbers = tstl::resize(numbers, 8, a);
    for (int n : numbers) {
        std::printf("%d ", n);
    }
    std::printf("\n");

    // Raw bytes with a chosen alignment.
    void *bytes = tstl::alloc_bytes(64, 16, a);
    tstl::free_bytes(bytes, 64, 16, a);

    // Plain alloc() would panic here
    // try_alloc() returns the error instead.
    auto [too_big, err] = tstl::try_alloc<int>(1'000'000, a);
    if (err == tstl::alloc_error::out_of_memory) {
        std::printf("1000000 ints do not fit, got an empty view of length %zu\n", too_big.len);
    }

    // Free one block
    tstl::free(numbers, a);
    // everything at once.
    tstl::free_all(a);
}
