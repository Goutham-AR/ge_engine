#include <doctest/doctest.h>

#include "gengine/core/math/common.hh"
#include "gengine/core/math/mat4.hh"
#include "gengine/renderer/render_world.hh"
#include "gengine/runtime/render_extraction.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/hierarchy.hh"
#include "gengine/scene/world.hh"

using namespace ge;
using namespace ge::scene;

namespace {
    Entity spawn(World& world, Vec3 at) {
        const Entity e = world.create();
        world.add<Transform>(e, at, Quat::identity(), Vec3{1, 1, 1});
        return e;
    }
}  // namespace

TEST_CASE("extraction uses the camera's inverse world matrix and a reverse-Z projection") {
    World world;
    const Entity camera = spawn(world, {0, 1, 2});
    world.add<Parent>(camera, spawn(world, {0, 0, 3}));
    world.add<Camera>(camera, 0.9f, 0.2f, 300.0f);
    update_world_transforms(world);
    renderer::RenderWorld out;
    REQUIRE(runtime::extract_render_world(world, 2.0f, out));
    CHECK(approx_equal(out.camera_position, Vec3{0, 1, 5}));
    CHECK(approx_equal(out.view, translation({0, -1, -5})));
    CHECK(approx_equal(out.projection, perspective_reverse_z(0.9f, 2.0f, 0.2f, 300.0f)));
}

TEST_CASE("extraction without a camera returns false") {
    World world;
    const Entity mesh = spawn(world, {});
    world.add<MeshRenderer>(mesh, Guid{1, 1});
    update_world_transforms(world);
    renderer::RenderWorld out;
    out.objects.push_back({});  // stale data from a previous frame
    CHECK_FALSE(runtime::extract_render_world(world, 1.0f, out));
    CHECK(out.objects.empty());
}

TEST_CASE("one render object per mesh entity, with its world matrix and material") {
    World world;
    const Entity camera = spawn(world, {0, 0, 5});
    world.add<Camera>(camera);
    const Entity a = spawn(world, {1, 0, 0});
    world.add<MeshRenderer>(a, Guid{1, 1}, Guid{2, 2}, Vec4{1, 0, 0, 1}, 0.5f, 0.25f);
    const Entity b = spawn(world, {0, 3, 0});
    world.add<Parent>(b, a);
    world.add<MeshRenderer>(b, Guid{3, 3});
    spawn(world, {9, 9, 9});  // transform only: not drawn
    update_world_transforms(world);

    renderer::RenderWorld out;
    REQUIRE(runtime::extract_render_world(world, 1.0f, out));
    REQUIRE(out.objects.size() == 2);
    const auto& first = out.objects[0].mesh == Guid{1, 1} ? out.objects[0] : out.objects[1];
    const auto& second = out.objects[0].mesh == Guid{1, 1} ? out.objects[1] : out.objects[0];
    CHECK(first.metallic == 0.5f);
    CHECK(first.roughness == 0.25f);
    CHECK(second.metallic == 0.0f);
    CHECK(second.roughness == 1.0f);
    CHECK(first.texture == Guid{2, 2});
    CHECK(first.base_color == Vec4{1, 0, 0, 1});
    CHECK(approx_equal(first.world, translation({1, 0, 0})));
    CHECK(approx_equal(second.world, translation({1, 3, 0})));  // inherits a's translation
    CHECK_FALSE(second.texture.valid());
}

TEST_CASE("a mesh entity without a WorldTransform yet is not drawn") {
    World world;
    world.add<Camera>(spawn(world, {0, 0, 5}));
    const Entity mesh = spawn(world, {});
    world.add<MeshRenderer>(mesh, Guid{1, 1});
    update_world_transforms(world);
    const Entity late = world.create();  // added after the transform update
    world.add<MeshRenderer>(late, Guid{4, 4});
    renderer::RenderWorld out;
    REQUIRE(runtime::extract_render_world(world, 1.0f, out));
    CHECK(out.objects.size() == 1);
}

TEST_CASE("objects are extracted without a camera and the view is left alone") {
    World world;
    world.add<MeshRenderer>(spawn(world, {1, 2, 3}), Guid{1, 1});
    update_world_transforms(world);
    renderer::RenderWorld out;
    out.camera_position = {0, 0, 7};
    out.view = translation({0, 0, -7});
    out.objects.resize(3);  // stale data from a previous frame
    runtime::extract_render_objects(world, out);
    REQUIRE(out.objects.size() == 1);
    CHECK(out.objects[0].mesh == Guid{1, 1});
    CHECK(approx_equal(out.objects[0].world, translation({1, 2, 3})));
    CHECK(out.camera_position == Vec3{0, 0, 7});
    CHECK(approx_equal(out.view, translation({0, 0, -7})));
}
