/**
 * @file platform.hpp
 * @brief Platform detection, build switches, comp specific macros.
 */

#pragma once

#if defined(_MSVC_LANG)
# define TSTL_CPLUSPLUS _MSVC_LANG
#else
# define TSTL_CPLUSPLUS __cplusplus
#endif

#if TSTL_CPLUSPLUS <= 202002L
# error "tstl requires C++23."
#endif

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

#if defined(__x86_64__) || defined(_M_X64)
# define TSTL_ARCH_X64 1
# define TSTL_ARCH_ARM64 0
#elif defined(__aarch64__) || defined(_M_ARM64)
# define TSTL_ARCH_X64 0
# define TSTL_ARCH_ARM64 1
#else
# error "[tstl] Only x64 and arm64 are supported."
#endif

#if !defined(TSTL_DEBUG) || !defined(TSTL_ASSERTS) || !defined(TSTL_MEMORY_DEBUG)
# error "[tstl] TSTL_DEBUG, TSTL_ASSERTS and TSTL_MEMORY_DEBUG must come from the build (link tstl::tstl)."
#endif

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

#if TSTL_COMPILER_MSVC
# define TSTL_NO_INLINE __declspec(noinline)
#else
# define TSTL_NO_INLINE __attribute__((noinline))
#endif

#if defined(_MSC_VER)
# define TSTL_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
#else
# define TSTL_NO_UNIQUE_ADDRESS [[no_unique_address]]
#endif

#define TSTL_CONCAT_IMPL(a, b) a##b
#define TSTL_CONCAT(a, b) TSTL_CONCAT_IMPL(a, b)

#define TSTL_UNIQUE_NAME(prefix) TSTL_CONCAT(prefix, __LINE__)
