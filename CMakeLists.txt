cmake_minimum_required(VERSION 3.28)

project(tstl LANGUAGES CXX)

# Project options 
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Source files
set(tstl_headers
    "src/tstl/types.hpp"
    "src/tstl/platform.hpp"
    "src/tstl/assert.hpp"
    "src/tstl/bit.hpp"
    "src/tstl/mem.hpp"
    "src/tstl/utility.hpp"
    "src/tstl/allocator.hpp"
    "src/tstl/fixed_buffer.hpp"
)
set(tstl_sources
    "src/tstl/assert.cpp"
)


# ---
add_library(tstl STATIC ${tstl_headers} ${tstl_sources})
add_library(tstl::tstl ALIAS tstl)
target_compile_features(tstl PUBLIC cxx_std_23)
target_include_directories(tstl PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
# ---

# Compiler flags
set(tstl_gcc_opt
    -Wall -Wextra -Wpedantic
    -Wconversion -Wsign-conversion
    -Wshadow -Wnon-virtual-dtor -Wold-style-cast
    -Woverloaded-virtual -Wimplicit-fallthrough -Wundef
    -Wduplicated-cond -Wduplicated-branches -Wlogical-op)

set(tstl_clang_opt
    -Wall -Wextra -Wpedantic
    -Wconversion -Wsign-conversion
    -Wshadow-all -Wnon-virtual-dtor -Wold-style-cast
    -Woverloaded-virtual -Wimplicit-fallthrough -Wundef)

set(tstl_msvc_opt
    /W4 /permissive-
    /w14242 /w14254 /w14365
    /w14265
    /w14263 /w14266
    /w15262
    /w14668
    /w14296)

function(tstl_set_compiler_options target)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(${target} PRIVATE ${tstl_gcc_opt})
    elseif(MSVC)
        target_compile_options(${target} PRIVATE ${tstl_msvc_opt})
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE ${tstl_clang_opt})
    else()
        message(FATAL_ERROR "[${target}]: unsupported compiler of name ${CMAKE_CXX_COMPILER_ID}")
    endif()
endfunction()
tstl_set_compiler_options(tstl)
if(EXISTS "/etc/NIXOS")
    message(STATUS "[tstl]: Your build is reproducible.")
endif()

# Sanitizers
# usage:
# cmake -B build-asan -DTSTL_SANITIZER=address
# or 
# cmake -B build-tsan -DTSTL_SANITIZER=thread
set(TSTL_SANITIZER "none" CACHE STRING "Sanitizer: none, address, thread")
set_property(CACHE TSTL_SANITIZER PROPERTY STRINGS none address thread)

if(TSTL_SANITIZER STREQUAL "address")
    if(MSVC)
        target_compile_options(tstl PUBLIC /fsanitize=address)
        target_link_options(tstl PUBLIC /INCREMENTAL:NO)
        string(REPLACE "/RTC1" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
    else()
        set(tstl_san_opt
            -fsanitize=address,undefined,float-divide-by-zero
            -fno-sanitize-recover=all
            -fno-omit-frame-pointer)
        target_compile_options(tstl PUBLIC ${tstl_san_opt})
        target_link_options(tstl PUBLIC ${tstl_san_opt})
    endif()

elseif(TSTL_SANITIZER STREQUAL "thread")
    if(MSVC)
        message(FATAL_ERROR "[tstl]: ThreadSanitizer is not available on MSVC")
    endif()
    set(tstl_san_opt
        -fsanitize=thread
        -fno-omit-frame-pointer)
    target_compile_options(tstl PUBLIC ${tstl_san_opt})
    target_link_options(tstl PUBLIC ${tstl_san_opt})

elseif(NOT TSTL_SANITIZER STREQUAL "none")
    message(FATAL_ERROR "[tstl]: unknown TSTL_SANITIZER value '${TSTL_SANITIZER}'")
endif()

if(PROJECT_IS_TOP_LEVEL)
    enable_testing()
    add_subdirectory(tests)
    # add_subdirectory(examples)
else()
    message(STATUS "[tstl]: Building in embedded mode. Tests and examples are disabled.")
endif()
