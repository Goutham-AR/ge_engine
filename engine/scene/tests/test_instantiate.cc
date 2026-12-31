#include <doctest/doctest.h>

#include "gengine/assets/formats.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/hierarchy.hh"
#include "gengine/scene/instantiate.hh"
#include "gengine/scene/world.hh"

using namespace ge;
using namespace ge::scene;

namespace {
    assets::SceneData sample() {
        assets::SceneData scene;
        scene.nodes.push_back(assets::SceneNode{.name = "root", .parent = -1, .translation = {1, 0, 0}});
        assets::SceneNode child{.name = "child", .parent = 0, .translation = {0, 2, 0}};
        child.mesh = Guid{5, 6};
        child.texture = Guid{7, 8};
        child.base_color = Vec4{0.5f, 0.5f, 0.5f, 1};
        child.metallic = 0.25f;
        child.roughness = 0.5f;
        scene.nodes.push_back(child);
        scene.nodes.push_back(assets::SceneNode{.name = "second_root", .parent = -1, .scale = {3, 3, 3}});
        return scene;
    }
}  // namespace

TEST_CASE("instantiate creates one entity per node with names, transforms and parents") {
    World world;
    const auto entities = instantiate(world, sample());
    REQUIRE(entities.size() == 3);
    CHECK(world.get<Name>(entities[0])->value == "root");
    CHECK(world.get<Name>(entities[1])->value == "child");
    CHECK(world.get<Transform>(entities[1])->translation == Vec3{0, 2, 0});
    CHECK(world.get<Transform>(entities[2])->scale == Vec3{3, 3, 3});
    CHECK_FALSE(world.has<Parent>(entities[0]));
    REQUIRE(world.has<Parent>(entities[1]));
    CHECK(world.get<Parent>(entities[1])->entity == entities[0]);
    const auto* renderer = world.get<MeshRenderer>(entities[1]);
    REQUIRE(renderer != nullptr);
    CHECK(renderer->metallic == 0.25f);
    CHECK(renderer->roughness == 0.5f);
    CHECK(renderer->mesh == Guid{5, 6});
    CHECK(renderer->texture == Guid{7, 8});
    CHECK(renderer->base_color == Vec4{0.5f, 0.5f, 0.5f, 1});
}

TEST_CASE("nodes without a mesh have no MeshRenderer") {
    World world;
    const auto entities = instantiate(world, sample());
    CHECK_FALSE(world.has<MeshRenderer>(entities[0]));
    CHECK_FALSE(world.has<MeshRenderer>(entities[2]));
}

TEST_CASE("roots attach to the given parent") {
    World world;
    const Entity anchor = world.create();
    world.add<Transform>(anchor, Vec3{10, 0, 0}, Quat::identity(), Vec3{1, 1, 1});
    const auto entities = instantiate(world, sample(), anchor);
    CHECK(world.get<Parent>(entities[0])->entity == anchor);
    CHECK(world.get<Parent>(entities[2])->entity == anchor);
    CHECK(world.get<Parent>(entities[1])->entity == entities[0]);
    update_world_transforms(world);
    CHECK(approx_equal(transform_point(world.get<WorldTransform>(entities[1])->matrix, Vec3{}), Vec3{11, 2, 0}));
}
