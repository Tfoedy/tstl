cmake_minimum_required(VERSION 3.28)

project(tstl LANGUAGES CXX)

# Project options 
if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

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
    "src/tstl/counting_allocator.hpp"
    "src/tstl/failing_allocator.hpp"
    "src/tstl/panic_on_failure.hpp"
    "src/tstl/view.hpp"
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

# Build type
set(TSTL_DEBUG "AUTO" CACHE STRING "tstl debug build: AUTO (on in Debug), ON, OFF")
set(TSTL_ASSERTS "AUTO" CACHE STRING "TSTL_ASSERT checks: AUTO (follows TSTL_DEBUG), ON, OFF")
set(TSTL_MEMORY_DEBUG "AUTO" CACHE STRING "Allocator debug checks: AUTO (follows TSTL_DEBUG), ON, OFF")

set(tstl_auto "$<CONFIG:Debug>")
foreach(tstl_switch TSTL_DEBUG TSTL_ASSERTS TSTL_MEMORY_DEBUG)
    set_property(CACHE ${tstl_switch} PROPERTY STRINGS AUTO ON OFF)
    if(${tstl_switch} STREQUAL "AUTO")
        set(${tstl_switch}_value "${tstl_auto}")
    elseif(${tstl_switch} MATCHES "^(ON|OFF)$")
        set(${tstl_switch}_value "$<BOOL:${${tstl_switch}}>")
    else()
        message(FATAL_ERROR "[tstl]: ${tstl_switch} must be AUTO, ON or OFF, not '${${tstl_switch}}'")
    endif()
    if(tstl_switch STREQUAL "TSTL_DEBUG")
        set(tstl_auto "${TSTL_DEBUG_value}")
    endif()
endforeach()

target_compile_definitions(tstl PUBLIC
    TSTL_DEBUG=${TSTL_DEBUG_value}
    TSTL_ASSERTS=${TSTL_ASSERTS_value}
    TSTL_MEMORY_DEBUG=${TSTL_MEMORY_DEBUG_value})

# Compiler flags
set(tstl_gcc_clang_lang_opt -fno-exceptions -fno-rtti)
set(tstl_msvc_lang_opt /GR- /EHs-c-)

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
        target_compile_options(${target} PRIVATE ${tstl_gcc_opt} ${tstl_gcc_clang_lang_opt})
    elseif(MSVC)
        target_compile_options(${target} PRIVATE ${tstl_msvc_opt} ${tstl_msvc_lang_opt})
        target_compile_definitions(${target} PRIVATE _HAS_EXCEPTIONS=0)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE ${tstl_clang_opt} ${tstl_gcc_clang_lang_opt})
    else()
        message(FATAL_ERROR "[${target}]: unsupported compiler of name ${CMAKE_CXX_COMPILER_ID}")
    endif()
endfunction()
tstl_set_compiler_options(tstl)

# Sanitizers
# usage: cmake -B build-asan -DTSTL_SANITIZER=address
set(TSTL_SANITIZER "none" CACHE STRING "Sanitizer: none, address")
set_property(CACHE TSTL_SANITIZER PROPERTY STRINGS none address)

if(TSTL_SANITIZER STREQUAL "address")
    if(MSVC)
        message(FATAL_ERROR "[tstl]: TSTL_SANITIZER is not supported on MSVC yet")
    endif()
    set(tstl_san_opt
        -fsanitize=address,undefined,float-divide-by-zero
        -fno-sanitize-recover=all
        -fno-omit-frame-pointer)
    target_compile_options(tstl PUBLIC ${tstl_san_opt})
    target_link_options(tstl PUBLIC ${tstl_san_opt})
elseif(NOT TSTL_SANITIZER STREQUAL "none")
    message(FATAL_ERROR "[tstl]: unknown TSTL_SANITIZER value '${TSTL_SANITIZER}'")
endif()

if(PROJECT_IS_TOP_LEVEL)
    enable_testing()
    add_subdirectory(tests)
    add_subdirectory(examples)
else()
    message(STATUS "[tstl]: Building in embedded mode. Tests and examples are disabled.")
endif()
