/**
 * @file platform.hpp
 * @brief Platform and ASan detection.
 */

#pragma once

#if !defined(TSTL_DEBUG)
# error "[tstl] TSTL_DEBUG must come from the build."
#endif

#if defined(_WIN32)
# define TSTL_OS_WINDOWS 1
#else
# define TSTL_OS_WINDOWS 0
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
# if defined(__GNUC__) && !defined(__clang__)
#  define TSTL_ASAN_NO_ACCESS __attribute__((access(none, 1)))
# else
#  define TSTL_ASAN_NO_ACCESS
# endif
extern "C" TSTL_ASAN_NO_ACCESS void __asan_poison_memory_region(void const volatile *addr, decltype(sizeof 0) size);
extern "C" void __asan_unpoison_memory_region(void const volatile *addr, decltype(sizeof 0) size);
# define TSTL_ASAN_POISON(ptr, size) __asan_poison_memory_region((ptr), (size))
# define TSTL_ASAN_UNPOISON(ptr, size) __asan_unpoison_memory_region((ptr), (size))
#else
# define TSTL_ASAN_POISON(ptr, size) ((void)(ptr), (void)(size))
# define TSTL_ASAN_UNPOISON(ptr, size) ((void)(ptr), (void)(size))
#endif
