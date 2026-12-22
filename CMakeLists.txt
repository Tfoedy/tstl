cmake_minimum_required(VERSION 3.28)
project(tstl LANGUAGES CXX)

if(PROJECT_IS_TOP_LEVEL AND NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(TSTL_DEBUG "$<CONFIG:Debug>" CACHE STRING "Asserts and memory debug fill (ON/OFF, default: on in Debug)")
set(TSTL_SANITIZE "" CACHE STRING "Value for -fsanitize=, e.g. address,undefined")

# Directory scope: covers tstl, tests and examples, never a parent project.
if(MSVC)
    add_compile_options(/W4 /GR- /EHs-c-)
    add_compile_definitions(_HAS_EXCEPTIONS=0)
else()
    add_compile_options(
        -fno-exceptions -fno-rtti
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion
        -Wshadow -Wold-style-cast -Wimplicit-fallthrough -Wundef)
endif()

add_library(tstl STATIC src/tstl/alloc.cpp src/tstl/assert.cpp)
add_library(tstl::tstl ALIAS tstl)
target_compile_features(tstl PUBLIC cxx_std_23)
target_include_directories(tstl PUBLIC src)
target_compile_definitions(tstl PUBLIC TSTL_DEBUG=$<BOOL:${TSTL_DEBUG}>)

if(TSTL_SANITIZE)
    target_compile_options(tstl PUBLIC -fsanitize=${TSTL_SANITIZE} -fno-sanitize-recover=all -fno-omit-frame-pointer)
    target_link_options(tstl PUBLIC -fsanitize=${TSTL_SANITIZE})
endif()

if(PROJECT_IS_TOP_LEVEL)
    enable_testing()
    add_subdirectory(tests)
    add_subdirectory(examples)
endif()
