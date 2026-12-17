#pragma once

#include <version>

#if defined(__clang__)
#    define TSTL_COMPILER_CLANG 1
#    define TSTL_COMPILER_GCC 0
#    define TSTL_COMPILER_MSVC 0
#elif defined(__GNUC__)
#    define TSTL_COMPILER_CLANG 0
#    define TSTL_COMPILER_GCC 1
#    define TSTL_COMPILER_MSVC 0
#elif defined(_MSC_VER)
#    define TSTL_COMPILER_CLANG 0
#    define TSTL_COMPILER_GCC 0
#    define TSTL_COMPILER_MSVC 1
#else
#    error "[tstl]: unsupported compiler"
#endif

#if defined(_MSC_VER)
#    define TSTL_ABI_MSVC 1
#else
#    define TSTL_ABI_MSVC 0
#endif

#if defined(_WIN32)
#    define TSTL_OS_WINDOWS 1
#    define TSTL_OS_LINUX 0
#elif defined(__linux__)
#    define TSTL_OS_WINDOWS 0
#    define TSTL_OS_LINUX 1
#else
#    error "[tstl]: unsupported operating system"
#endif
