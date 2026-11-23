add_executable(gengine_tests
    test_main.cc
    test_version.cc
    test_log.cc
    test_assert.cc
)

target_link_libraries(gengine_tests PRIVATE gengine doctest::doctest)
ge_target_options(gengine_tests)

add_test(NAME gengine_tests COMMAND gengine_tests)
