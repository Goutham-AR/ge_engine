# Backend-agnostic rendering hardware interface. No graphics-API types may appear in these headers.
ge_add_module(rhi
    SOURCES
        src/deferred_deletion.cc
    PUBLIC_DEPS gengine::core gengine::platform
)

ge_add_module_tests(rhi
    SOURCES
        tests/test_handle_pool.cc
        tests/test_deferred_deletion.cc
        tests/test_interfaces.cc
)
