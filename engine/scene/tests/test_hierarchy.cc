#include <doctest/doctest.h>

#include <algorithm>

#include <string_view>

#include "gengine/core/log.hh"
#include "gengine/core/math/common.hh"
#include "gengine/core/math/transform.hh"
#include "gengine/core/reflect.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/hierarchy.hh"
#include "gengine/scene/world.hh"

using namespace ge;
using namespace ge::scene;

namespace {
    Entity spawn(World& world, Vec3 translation, Entity parent = {}, Quat rotation = Quat::identity()) {
        const Entity e = world.create();
        world.add<Transform>(e, translation, rotation, Vec3{1, 1, 1});
        if (parent.valid()) {
            world.add<Parent>(e, parent);
        }
        return e;
    }

    Vec3 world_position(const World& world, Entity e) {
        const auto* wt = world.get<WorldTransform>(e);
        REQUIRE(wt != nullptr);
        return transform_point(wt->matrix, Vec3{0, 0, 0});
    }
}  // namespace

TEST_CASE("child world transform composes with its parent") {
    World world;
    const Quat turn = from_axis_angle({0, 1, 0}, radians(90.0f));
    const Entity parent = spawn(world, {1, 0, 0}, {}, turn);
    const Entity child = spawn(world, {0, 0, -1}, parent);
    update_world_transforms(world);
    const Vec3 expected = transform_point(compose(Trs{.translation = {1, 0, 0}, .rotation = turn}), Vec3{0, 0, -1});
    CHECK(approx_equal(world_position(world, child), expected));
    CHECK(approx_equal(world_position(world, parent), Vec3{1, 0, 0}));
}

TEST_CASE("three-level chain propagates regardless of creation order") {
    World world;
    // Create the grandchild first, then wire parents up afterwards.
    const Entity grandchild = spawn(world, {0, 0, 1});
    const Entity child = spawn(world, {0, 1, 0});
    const Entity root = spawn(world, {1, 0, 0});
    world.add<Parent>(grandchild, child);
    world.add<Parent>(child, root);
    update_world_transforms(world);
    CHECK(approx_equal(world_position(world, grandchild), Vec3{1, 1, 1}));

    // A second update after moving the root picks up the change.
    world.get<Transform>(root)->translation = Vec3{5, 0, 0};
    update_world_transforms(world);
    CHECK(approx_equal(world_position(world, grandchild), Vec3{5, 1, 1}));
}

TEST_CASE("child of a destroyed parent becomes a root") {
    World world;
    const Entity parent = spawn(world, {10, 0, 0});
    const Entity child = spawn(world, {1, 0, 0}, parent);
    world.destroy(parent);
    update_world_transforms(world);
    CHECK(approx_equal(world_position(world, child), Vec3{1, 0, 0}));
}

TEST_CASE("entity whose parent has no Transform is a root") {
    World world;
    const Entity bare = world.create();
    const Entity child = spawn(world, {2, 0, 0}, bare);
    update_world_transforms(world);
    CHECK(approx_equal(world_position(world, child), Vec3{2, 0, 0}));
}

TEST_CASE("destroy_hierarchy removes the subtree only") {
    World world;
    const Entity root = spawn(world, {});
    const Entity a = spawn(world, {}, root);
    const Entity c = spawn(world, {}, a);
    const Entity b = spawn(world, {}, root);
    const Entity d = spawn(world, {});
    CHECK(destroy_hierarchy(world, a) == 2);
    CHECK_FALSE(world.alive(a));
    CHECK_FALSE(world.alive(c));
    CHECK(world.alive(root));
    CHECK(world.alive(b));
    CHECK(world.alive(d));
    CHECK(destroy_hierarchy(world, a) == 0);  // stale root
}

TEST_CASE("components are reflected") {
    register_components();
    const TypeInfo* mesh = find_type("MeshRenderer");
    REQUIRE(mesh != nullptr);
    CHECK(mesh->find_field("mesh") != nullptr);
    CHECK(mesh->find_field("texture") != nullptr);
    REQUIRE(mesh->find_field("base_color") != nullptr);
    CHECK(mesh->find_field("base_color")->kind == FieldKind::Vec4);
    CHECK(find_type("Transform") != nullptr);
    CHECK(find_type("Transform")->find_field("rotation")->kind == FieldKind::Quat);
    CHECK(find_type("Name") != nullptr);
    CHECK(find_type("Camera") != nullptr);
    CHECK(find_type("Parent") == nullptr);
}

TEST_CASE("a parent cycle is broken and reported instead of looping") {
    World world;
    const Entity a = spawn(world, {1, 0, 0});
    const Entity b = spawn(world, {0, 1, 0}, a);
    world.add<Parent>(a, b);  // a -> b -> a
    int warnings = 0;
    Log::set_sink([&](LogLevel level, std::string_view) { warnings += level == LogLevel::Warn ? 1 : 0; });
    update_world_transforms(world);
    Log::reset_sink();
    CHECK(warnings >= 1);
    // One of the two is treated as a root; both get finite world transforms.
    CHECK(world.has<WorldTransform>(a));
    CHECK(world.has<WorldTransform>(b));
    const bool a_root = approx_equal(world_position(world, a), Vec3{1, 0, 0});
    const bool b_root = approx_equal(world_position(world, b), Vec3{0, 1, 0});
    CHECK((a_root || b_root));
}

TEST_CASE("descendants lists every level without the root") {
    World world;
    const Entity root = world.create();
    const Entity child = world.create();
    const Entity grandchild = world.create();
    const Entity other = world.create();
    world.add<Parent>(child, root);
    world.add<Parent>(grandchild, child);

    const auto below = descendants(world, root);
    CHECK(below.size() == 2);
    CHECK(std::ranges::find(below, child) != below.end());
    CHECK(std::ranges::find(below, grandchild) != below.end());
    CHECK(descendants(world, other).empty());

    world.add<Parent>(root, grandchild);  // a cycle: root is still not its own descendant
    CHECK(descendants(world, root).size() == 2);

    world.destroy(root);
    CHECK(descendants(world, root).empty());
}
