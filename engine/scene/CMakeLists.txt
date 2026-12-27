# Scene: archetype ECS, engine components and the transform hierarchy.
ge_add_module(scene
    SOURCES
        src/world.cc
        src/archetype.cc
        src/components.cc
        src/component_registry.cc
        src/hierarchy.cc
        src/instantiate.cc
        src/scene_text_io.cc
    PUBLIC_DEPS gengine::assets gengine::core
)

ge_add_module_tests(scene
    SOURCES
        tests/test_world.cc
        tests/test_component_registry.cc
        tests/test_hierarchy.cc
        tests/test_instantiate.cc
        tests/test_scene_text_io.cc
)
