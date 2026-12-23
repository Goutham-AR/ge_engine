ge_add_module(runtime
    SOURCES
        src/application.cc
    PUBLIC_DEPS gengine::core gengine::platform
)

ge_add_module_tests(runtime
    SOURCES
        tests/test_application.cc
)
