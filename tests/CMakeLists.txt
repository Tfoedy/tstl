add_executable(tstl_tests
    src/main.cpp
    src/bit.cpp
    src/mem.cpp
    src/utility.cpp
    src/fixed_buffer.cpp
)

# doctest.h inclusion
target_include_directories(tstl_tests SYSTEM PRIVATE include)
target_link_libraries(tstl_tests PRIVATE tstl::tstl)

tstl_set_compiler_options(tstl_tests)

add_test(NAME tstl COMMAND tstl_tests)
