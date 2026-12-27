# Assets: cooked binary formats, .meta sidecars, the manifest and the runtime loader.
ge_add_module(assets
    SOURCES
        src/formats.cc
        src/meta.cc
        src/manifest.cc
        src/loader.cc
        src/scene_text.cc
    PUBLIC_DEPS gengine::core
)

ge_add_module_tests(assets
    SOURCES
        tests/test_formats.cc
        tests/test_meta.cc
        tests/test_loader.cc
        tests/test_scene_text.cc
)
