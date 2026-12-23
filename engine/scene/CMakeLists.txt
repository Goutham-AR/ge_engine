# Scene: archetype ECS, engine components and the transform hierarchy.
ge_add_module(scene
    SOURCES
        src/world.cc
        src/archetype.cc
        src/components.cc
        src/hierarchy.cc
    PUBLIC_DEPS gengine::core
)

ge_add_module_tests(scene
    SOURCES
        tests/test_world.cc
        tests/test_hierarchy.cc
)
