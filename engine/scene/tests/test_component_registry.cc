#include <doctest/doctest.h>

#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/world.hh"

using namespace ge;
using namespace ge::scene;

namespace {
    struct Spinner {
        f32 speed = 2.0f;
    };
}  // namespace

TEST_CASE("components are listed in registration order") {
    register_components();
    const auto types = component_types();
    REQUIRE(types.size() >= 5);
    CHECK(types[0].info->name == "Name");
    CHECK(types[1].info->name == "Transform");
    CHECK(types[2].info->name == "MeshRenderer");
    CHECK(types[3].info->name == "Camera");
    CHECK(types[4].info->name == "Script");
    const auto count = types.size();
    register_components();
    CHECK(component_types().size() == count);
}

TEST_CASE("a component is added, read and removed by name") {
    register_components();
    World world;
    const Entity e = world.create();
    const ComponentType* camera = find_component_type("Camera");
    REQUIRE(camera != nullptr);
    CHECK(camera->get(world, e) == nullptr);
    CHECK_FALSE(camera->remove(world, e));

    auto* c = static_cast<Camera*>(camera->add(world, e));
    REQUIRE(c != nullptr);
    CHECK(c->z_far == 1000.0f);
    CHECK(camera->get(world, e) == c);
    CHECK(camera->get_const(world, e) == c);

    c->z_far = 50.0f;
    CHECK(camera->add(world, e) == c);  // an existing component keeps its values
    CHECK(c->z_far == 50.0f);

    CHECK(camera->remove(world, e));
    CHECK_FALSE(world.has<Camera>(e));
}

TEST_CASE("a stale entity gets no component") {
    register_components();
    World world;
    const Entity e = world.create();
    world.destroy(e);
    CHECK(find_component_type("Camera")->add(world, e) == nullptr);
    CHECK(find_component_type("Camera")->get(world, e) == nullptr);
}

TEST_CASE("Name and Transform are not removable") {
    register_components();
    CHECK_FALSE(find_component_type("Name")->removable);
    CHECK_FALSE(find_component_type("Transform")->removable);
    CHECK(find_component_type("MeshRenderer")->removable);
    CHECK(find_component_type("Camera")->removable);
    CHECK(find_component_type("Missing") == nullptr);
}

TEST_CASE("fields carry the hints the inspector needs") {
    register_components();
    CHECK(find_component_type("Camera")->info->find_field("fov_y_radians")->hint == "radians");
    CHECK(find_component_type("MeshRenderer")->info->find_field("base_color")->hint == "color");
    CHECK(find_component_type("MeshRenderer")->info->find_field("mesh")->hint == "asset:mesh");
    CHECK(find_component_type("MeshRenderer")->info->find_field("texture")->hint == "asset:texture");
    CHECK(find_component_type("Script")->info->find_field("script")->hint == "asset:script");
}

TEST_CASE("a component from outside the engine joins the list") {
    register_components();
    register_component<Spinner>("Spinner").field("speed", &Spinner::speed);
    const ComponentType* spinner = find_component_type("Spinner");
    REQUIRE(spinner != nullptr);
    World world;
    const Entity e = world.create();
    CHECK(static_cast<Spinner*>(spinner->add(world, e))->speed == 2.0f);
    CHECK(world.has<Spinner>(e));
    CHECK(spinner->info->find_field("speed") != nullptr);
}

TEST_CASE("a component type compiled into another library gets the same id") {
    const u32 id = component_id<Camera>();
    // What component_id<Camera>() does there: the same type, but another copy of its tag.
    const char tag = 0;
    const TypeKey key{type_key<Camera>().name, &tag};
    const scene::detail::ComponentInfo info{.size = sizeof(Camera), .align = alignof(Camera)};
    CHECK(scene::detail::register_component(key, info) == id);
}
