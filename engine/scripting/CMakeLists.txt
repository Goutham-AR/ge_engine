# Scripting: runs the JavaScript that the asset cooker compiles from TypeScript.
ge_add_module(scripting
    SOURCES
        src/declarations.cc
        src/quickjs_runtime.cc
        src/quickjs_values.cc
    PUBLIC_DEPS gengine::platform gengine::scene gengine::core
    PRIVATE_DEPS ge_quickjs
)

ge_add_module_tests(scripting
    SOURCES
        tests/test_declarations.cc
        tests/test_script_runtime.cc
)
