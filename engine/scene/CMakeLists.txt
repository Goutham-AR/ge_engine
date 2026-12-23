# Scene: archetype ECS, engine components and the transform hierarchy.
ge_add_module(scene
    SOURCES
        src/world.cc
        src/archetype.cc
    PUBLIC_DEPS gengine::core
)

ge_add_module_tests(scene
    SOURCES
        tests/test_world.cc
)
