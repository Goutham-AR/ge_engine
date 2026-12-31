#include <doctest/doctest.h>

#include <limits>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "gengine/assets/scene_text.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/scene_text_io.hh"

using namespace ge;
using namespace ge::scene;

namespace {
    constexpr u64 kTruck = 0x91be04d27c5a1f38;
    constexpr u64 kWheel = 0x3f9c2a7b10d4e865;

    void add_truck(World& world) {
        const Entity e = world.create();
        world.add<Name>(e, "truck");
        world.add<Transform>(e, Vec3{1, 2, 3});
        world.add<PersistentId>(e, kTruck);
    }

    void add_wheel(World& world) {
        const Entity e = world.create();
        world.add<Camera>(e, 0.7f, 0.25f, 50.0f);
        world.add<MeshRenderer>(e, Guid{1, 2}, Guid{3, 4}, Vec4{0.1f, 0.2f, 0.3f, 0.4f}, 0.25f, 0.75f);
        world.add<Transform>(e, Vec3{0, 0.43f, 1.2f}, Quat{0.5f, 0.5f, 0.5f, 0.5f}, Vec3{2, 2, 2});
        world.add<Name>(e, "wheel \"front\"");
        world.add<PersistentId>(e, kWheel);
    }

    Entity find(const World& world, u64 id) {
        Entity found;
        world.each<PersistentId>([&](Entity e, const PersistentId& p) {
            if (p.value == id) {
                found = e;
            }
        });
        return found;
    }

    std::string save(const World& world) {
        const auto scene = to_scene_text(world);
        REQUIRE_MESSAGE(scene.has_value(), scene.error().message);
        return assets::write_scene_text(*scene);
    }

    Result<World> load(std::string_view text) {
        const auto scene = assets::parse_scene_text(text);
        REQUIRE_MESSAGE(scene.has_value(), scene.error().message);
        return from_scene_text(*scene);
    }
}  // namespace

TEST_CASE("a world round-trips through text") {
    register_components();
    World world;
    add_truck(world);
    add_wheel(world);
    world.add<Parent>(find(world, kWheel), find(world, kTruck));

    const std::string text = save(world);
    auto loaded = load(text);
    REQUIRE_MESSAGE(loaded.has_value(), loaded.error().message);
    CHECK(save(*loaded) == text);

    CHECK(loaded->size() == 2);
    const Entity truck = find(*loaded, kTruck);
    const Entity wheel = find(*loaded, kWheel);
    REQUIRE(loaded->has<Parent>(wheel));
    CHECK(loaded->get<Parent>(wheel)->entity == truck);
    CHECK_FALSE(loaded->has<Parent>(truck));
    CHECK(loaded->get<Name>(wheel)->value == "wheel \"front\"");
    CHECK(loaded->get<Transform>(wheel)->rotation == Quat{0.5f, 0.5f, 0.5f, 0.5f});
    CHECK(loaded->get<MeshRenderer>(wheel)->metallic == 0.25f);
    CHECK(loaded->get<MeshRenderer>(wheel)->roughness == 0.75f);
    CHECK(loaded->get<MeshRenderer>(wheel)->texture == Guid{3, 4});
    CHECK(loaded->get<Camera>(wheel)->z_far == 50.0f);
}

TEST_CASE("saving does not depend on creation order") {
    register_components();
    World a;
    add_truck(a);
    add_wheel(a);
    World b;
    add_wheel(b);
    add_truck(b);
    CHECK(save(a) == save(b));
}

TEST_CASE("a missing field keeps its default") {
    register_components();
    const auto world = load(
        "gengine-scene 1\nentity 0000000000000001\n  Name\n  Transform\n    translation 1 2 3\n"
        "  Camera\n    z_near 0.5\n  MeshRenderer\n    base_color 1 1 1 1\n");
    REQUIRE_MESSAGE(world.has_value(), world.error().message);
    const Entity e = find(*world, 1);
    CHECK(world->get<MeshRenderer>(e)->metallic == 0.0f);
    CHECK(world->get<MeshRenderer>(e)->roughness == 1.0f);
    CHECK(world->get<Camera>(e)->z_near == 0.5f);
    CHECK(world->get<Camera>(e)->z_far == 1000.0f);
    CHECK(world->get<Transform>(e)->scale == Vec3{1, 1, 1});
}

TEST_CASE("scenes that do not match the components name the line") {
    register_components();
    struct Row {
        std::string_view what;
        std::string text;
        std::string_view line;
    };
    const std::string head = "gengine-scene 1\nentity 0000000000000001\n";
    const std::vector<Row> rows{
        {"unknown component", head + "  Name\n  Transform\n  Missing\n", "line 5:"},
        {"unknown field", head + "  Name\n  Transform\n    colour 1\n", "line 5:"},
        {"wrong number count", head + "  Name\n  Transform\n    scale 1 1\n", "line 5:"},
        {"no Name", head + "  Transform\n", "line 2:"},
        {"no Transform", head + "  Name\n", "line 2:"},
        {"a component that is not on the list", head + "  Name\n  Transform\n  WorldTransform\n", "line 5:"},
    };
    for (const Row& row : rows) {
        CAPTURE(row.what);
        const auto world = load(row.text);
        REQUIRE_FALSE(world.has_value());
        CHECK(world.error().code == ErrorCode::InvalidArgument);
        CHECK_MESSAGE(world.error().message.starts_with(row.line), world.error().message);
    }
}

TEST_CASE("a parent that no longer exists is saved as a root") {
    register_components();
    World world;
    add_truck(world);
    add_wheel(world);
    world.add<Parent>(find(world, kWheel), find(world, kTruck));
    world.destroy(find(world, kTruck));
    CHECK(save(world).find("parent") == std::string::npos);

    // So is a parent that is not part of the scene itself.
    const Entity group = world.create();
    world.add<Parent>(find(world, kWheel), group);
    CHECK(save(world).find("parent") == std::string::npos);
}

TEST_CASE("a world that could not be read back is refused when saving") {
    register_components();
    World world;
    add_truck(world);
    add_wheel(world);
    const Entity wheel = find(world, kWheel);
    REQUIRE(to_scene_text(world).has_value());

    SUBCASE("a missing id") { world.remove<PersistentId>(wheel); }
    SUBCASE("two equal ids") { world.get<PersistentId>(wheel)->value = kTruck; }
    SUBCASE("a missing name") { world.remove<Name>(wheel); }
    SUBCASE("a number that is not finite") {
        world.get<Transform>(wheel)->scale.y = std::numeric_limits<f32>::infinity();
    }
    const auto scene = to_scene_text(world);
    REQUIRE_FALSE(scene.has_value());
    CHECK(scene.error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("assigned ids are unique and existing ids are kept") {
    World world;
    add_truck(world);
    for (int i = 0; i < 100; ++i) {
        world.add<Transform>(world.create());
    }
    world.create();  // no Transform: not part of a scene
    CHECK(assign_persistent_ids(world) == 100);
    CHECK(assign_persistent_ids(world) == 0);
    std::set<u64> ids;
    world.each<PersistentId>([&](Entity, const PersistentId& p) { ids.insert(p.value); });
    CHECK(ids.size() == 101);
    CHECK_FALSE(ids.contains(0));
    CHECK(ids.contains(kTruck));
}
