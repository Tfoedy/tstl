/**
 * @file platform.hpp
 * @brief Performs platform discriminations; platform-specific macros.
 */

#pragma once

// Language version
#if defined(_MSVC_LANG)
# define TSTL_CPLUSPLUS _MSVC_LANG
#else
# define TSTL_CPLUSPLUS __cplusplus
#endif

#if TSTL_CPLUSPLUS <= 202002L
# error "tstl requires C++23."
#endif

// Operating system
#if defined(_WIN32)
# define TSTL_OS_WINDOWS 1
# define TSTL_OS_LINUX 0
# define TSTL_OS_MACOS 0
#elif defined(__linux__) && !defined(__ANDROID__)
# define TSTL_OS_WINDOWS 0
# define TSTL_OS_LINUX 1
# define TSTL_OS_MACOS 0
#elif defined(__APPLE__) && defined(__MACH__)
# define TSTL_OS_WINDOWS 0
# define TSTL_OS_LINUX 0
# define TSTL_OS_MACOS 1
#else
# error "[tstl] For now, only Linux, Windows and macOS are supported."
#endif

#define TSTL_OS_POSIX (TSTL_OS_LINUX || TSTL_OS_MACOS)

// Compiler
#if defined(__clang__)
# define TSTL_COMPILER_CLANG 1
# define TSTL_COMPILER_MSVC 0
# define TSTL_COMPILER_GCC 0
#elif defined(_MSC_VER)
# define TSTL_COMPILER_CLANG 0
# define TSTL_COMPILER_MSVC 1
# define TSTL_COMPILER_GCC 0
#elif defined(__GNUC__)
# define TSTL_COMPILER_CLANG 0
# define TSTL_COMPILER_MSVC 0
# define TSTL_COMPILER_GCC 1
#else
# error "[tstl] Only gcc, clang and msvc are supported."
#endif

// Architecture
#if defined(__x86_64__) || defined(_M_X64)
# define TSTL_ARCH_X64 1
# define TSTL_ARCH_ARM64 0
#elif defined(__aarch64__) || defined(_M_ARM64)
# define TSTL_ARCH_X64 0
# define TSTL_ARCH_ARM64 1
#else
# error "[tstl] Only x64 and arm64 are supported."
#endif

#if TSTL_OS_MACOS && TSTL_ARCH_ARM64
# define TSTL_CACHE_LINE 128
#else
# define TSTL_CACHE_LINE 64
#endif

// Build configuration
#if !defined(TSTL_DEBUG)
# if defined(NDEBUG)
#  define TSTL_DEBUG 0
# else
#  define TSTL_DEBUG 1
# endif
#endif

#if !defined(TSTL_ASSERTS)
# define TSTL_ASSERTS TSTL_DEBUG
#endif

#if !defined(TSTL_MEMORY_DEBUG)
# define TSTL_MEMORY_DEBUG TSTL_DEBUG
#endif

// AddressSanitizer
#if defined(__SANITIZE_ADDRESS__)
# define TSTL_ASAN 1
#elif defined(__has_feature)
# if __has_feature(address_sanitizer)
#  define TSTL_ASAN 1
# endif
#endif
#if !defined(TSTL_ASAN)
# define TSTL_ASAN 0
#endif

#if TSTL_ASAN
extern "C" void __asan_poison_memory_region(void const volatile *addr, decltype(sizeof 0) size);
extern "C" void __asan_unpoison_memory_region(void const volatile *addr, decltype(sizeof 0) size);
# define TSTL_ASAN_POISON(ptr, size) __asan_poison_memory_region((ptr), (size))
# define TSTL_ASAN_UNPOISON(ptr, size) __asan_unpoison_memory_region((ptr), (size))
#else
# define TSTL_ASAN_POISON(ptr, size) ((void)(ptr), (void)(size))
# define TSTL_ASAN_UNPOISON(ptr, size) ((void)(ptr), (void)(size))
#endif

// Compiler helpers
#if TSTL_COMPILER_MSVC
# define TSTL_FORCE_INLINE __forceinline
# define TSTL_NO_INLINE __declspec(noinline)
#else
# define TSTL_FORCE_INLINE inline __attribute__((always_inline))
# define TSTL_NO_INLINE __attribute__((noinline))
#endif

// MSVC and clang-cl ignore the standard spelling; _MSC_VER covers both.
#if defined(_MSC_VER)
# define TSTL_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#else
# define TSTL_NO_UNIQUE_ADDRESS [[no_unique_address]]
#endif

#if TSTL_COMPILER_MSVC
# define TSTL_TRAP() __fastfail(7)
# define TSTL_DEBUG_BREAK() __debugbreak()
#elif TSTL_COMPILER_CLANG
# define TSTL_TRAP() __builtin_trap()
# define TSTL_DEBUG_BREAK() __builtin_debugtrap()
#elif TSTL_ARCH_X64
# define TSTL_TRAP() __builtin_trap()
# define TSTL_DEBUG_BREAK() __asm__ volatile("int3")
#else
# define TSTL_TRAP() __builtin_trap()
# define TSTL_DEBUG_BREAK() __asm__ volatile("brk #0xf000")
#endif

// Preprocessor utilities
#define TSTL_STRINGIFY_IMPL(x) #x
#define TSTL_STRINGIFY(x) TSTL_STRINGIFY_IMPL(x)

#define TSTL_CONCAT_IMPL(a, b) a##b
#define TSTL_CONCAT(a, b) TSTL_CONCAT_IMPL(a, b)

#define TSTL_UNIQUE_NAME(prefix) TSTL_CONCAT(prefix, __COUNTER__)
