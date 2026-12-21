add_executable(tstl_tests
    src/main.cpp
    src/bit.cpp
    src/mem.cpp
    src/utility.cpp
    src/allocator.cpp
    src/allocator_contract.cpp
    src/counting_allocator.cpp
    src/failing_allocator.cpp
    src/panic_on_failure.cpp
    src/fixed_buffer.cpp
    src/view.cpp
)

target_include_directories(tstl_tests SYSTEM PRIVATE include)
target_link_libraries(tstl_tests PRIVATE tstl::tstl)
target_compile_definitions(tstl_tests PRIVATE DOCTEST_CONFIG_NO_EXCEPTIONS_BUT_WITH_ALL_ASSERTS)

tstl_set_compiler_options(tstl_tests)

add_test(NAME tstl COMMAND tstl_tests)
