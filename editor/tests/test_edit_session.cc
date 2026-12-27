#include <doctest/doctest.h>

#include <filesystem>
#include <limits>
#include <span>
#include <string>

#include "edit_session.hh"
#include "gengine/core/file_io.hh"
#include "gengine/core/math/transform.hh"
#include "gengine/scene/components.hh"
#include "session_helpers.hh"

using namespace ge;
using namespace ge::editor;
using scene::Entity;
namespace fs = std::filesystem;

namespace {
    constexpr f32 kNan = std::numeric_limits<f32>::quiet_NaN();
    constexpr f32 kInf = std::numeric_limits<f32>::infinity();

    // Runs an edit that must fail and checks that it changed nothing.
    template <typename Fn>
    void check_refused(EditSession& session, ErrorCode code, Fn&& edit) {
        const std::string before = text_of(session);
        const bool unsaved = session.unsaved();
        const auto result = edit();
        REQUIRE_FALSE(result.has_value());
        CHECK_MESSAGE(result.error().code == code, result.error().message);
        CHECK_FALSE(result.error().message.empty());
        CHECK(session.unsaved() == unsaved);
        CHECK(text_of(session) == before);
    }

    void mark_saved(EditSession& session, const TempFolder& folder) {
        REQUIRE(session.save(folder.path() / "saved.scene").has_value());
        REQUIRE_FALSE(session.unsaved());
    }

    Mat4 world_matrix(EditSession& session, Entity entity) {
        session.update_transforms();
        const auto* transform = session.world().get<scene::WorldTransform>(entity);
        REQUIRE(transform != nullptr);
        return transform->matrix;
    }

    Entity destroyed_entity(EditSession& session) {
        const Entity entity = add_named(session, "gone");
        REQUIRE(session.destroy(entity).has_value());
        return entity;
    }
}  // namespace

TEST_CASE("a new session has one camera and nothing to save") {
    const EditSession session;
    CHECK(session.world().size() == 1);
    const Entity camera = find_named(session, "Camera");
    REQUIRE(session.world().alive(camera));
    CHECK(session.world().has<scene::Camera>(camera));
    CHECK(session.world().get<scene::Transform>(camera)->translation == Vec3{0.0f, 1.5f, 6.0f});
    CHECK_FALSE(session.unsaved());
    CHECK_FALSE(session.path().has_value());
    CHECK_FALSE(session.selection().valid());
}

TEST_CASE("a created entity has a name, transform and id, and is selected") {
    EditSession session;
    const auto parent = session.create_entity();
    REQUIRE(parent.has_value());
    REQUIRE(session.world().alive(*parent));
    CHECK(session.world().get<scene::Name>(*parent)->value == "Entity");
    CHECK(session.world().has<scene::Transform>(*parent));
    CHECK(session.world().get<scene::PersistentId>(*parent)->value != 0);
    CHECK_FALSE(session.world().has<scene::Parent>(*parent));
    CHECK(session.selection() == *parent);

    const auto child = session.create_entity(*parent);
    REQUIRE(child.has_value());
    CHECK(session.world().get<scene::Parent>(*child)->entity == *parent);
}

TEST_CASE("destroying a parent destroys every level and clears a selection inside it") {
    EditSession session;
    const Entity truck = add_named(session, "truck");
    const Entity wheel = add_named(session, "wheel", truck);
    const Entity bolt = add_named(session, "bolt", wheel);
    CHECK(session.descendant_count(truck) == 2);
    session.select(bolt);
    REQUIRE(session.destroy(truck).has_value());
    CHECK(session.world().size() == 1);  // the camera
    CHECK_FALSE(session.world().alive(bolt));
    CHECK_FALSE(session.selection().valid());
}

TEST_CASE("destroying another entity keeps the selection") {
    EditSession session;
    const Entity a = add_named(session, "a");
    const Entity b = add_named(session, "b");
    session.select(a);
    REQUIRE(session.destroy(b).has_value());
    CHECK(session.selection() == a);
}

TEST_CASE("selecting is not an edit and a stale entity clears the selection") {
    EditSession session;
    const Entity camera = find_named(session, "Camera");
    session.select(camera);
    CHECK(session.selection() == camera);
    CHECK_FALSE(session.unsaved());
    session.select(destroyed_entity(session));
    CHECK_FALSE(session.selection().valid());
}

TEST_CASE("reparenting keeps the world position") {
    EditSession session;
    const Entity parent = add_named(session, "parent");
    const Entity child = add_named(session, "child");
    f32 scale = 2.0f;
    SUBCASE("scale 2") { scale = 2.0f; }
    SUBCASE("a parent in millimetres") { scale = 0.001f; }
    REQUIRE(session.set_field(parent, "Transform", "translation", Vec3{10, 0, 0}).has_value());
    REQUIRE(session.set_field(parent, "Transform", "rotation", from_euler({0, radians(90.0f), 0})).has_value());
    REQUIRE(session.set_field(parent, "Transform", "scale", Vec3{scale, scale, scale}).has_value());
    REQUIRE(session.set_field(child, "Transform", "translation", Vec3{1, 2, 3}).has_value());
    REQUIRE(session.set_field(child, "Transform", "rotation", from_euler({0.3f, 0.2f, 0.1f})).has_value());

    const Mat4 before = world_matrix(session, child);
    REQUIRE(session.reparent(child, parent).has_value());
    CHECK(session.world().get<scene::Parent>(child)->entity == parent);
    CHECK(approx_equal(world_matrix(session, child), before, 1e-4f));
    CHECK_FALSE(session.world().get<scene::Transform>(child)->translation == Vec3{1, 2, 3});

    REQUIRE(session.reparent(child, {}).has_value());
    CHECK_FALSE(session.world().has<scene::Parent>(child));
    CHECK(approx_equal(world_matrix(session, child), before, 1e-4f));
}

TEST_CASE("reparenting is refused onto itself, onto a descendant, or with a zero scale") {
    EditSession session;
    const Entity truck = add_named(session, "truck");
    const Entity wheel = add_named(session, "wheel", truck);
    const Entity bolt = add_named(session, "bolt", wheel);
    const Entity flat = add_named(session, "flat");
    REQUIRE(session.set_field(flat, "Transform", "scale", Vec3{1, 0, 1}).has_value());
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.reparent(truck, truck); });
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.reparent(truck, bolt); });
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.reparent(truck, flat); });
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.reparent(flat, truck); });
}

TEST_CASE("components: duplicates, unknown types and required ones are refused") {
    EditSession session;
    const Entity camera = find_named(session, "Camera");
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.add_component(camera, "Camera"); });
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.add_component(camera, "Nope"); });
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.add_component(camera, "Parent"); });
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.remove_component(camera, "Name"); });
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.remove_component(camera, "Transform"); });
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.remove_component(camera, "Nope"); });
    check_refused(session, ErrorCode::InvalidArgument,
                  [&] { return session.remove_component(camera, "MeshRenderer"); });

    REQUIRE(session.add_component(camera, "MeshRenderer").has_value());
    CHECK(session.world().has<scene::MeshRenderer>(camera));
    REQUIRE(session.remove_component(camera, "Camera").has_value());
    CHECK_FALSE(session.world().has<scene::Camera>(camera));
}

TEST_CASE("set_field refuses the wrong kind, an unknown field, NaN and infinity") {
    EditSession session;
    const Entity e = find_named(session, "Camera");
    const auto refused = [&](std::string_view type, std::string_view field, const FieldValue& value) {
        CAPTURE(field);
        check_refused(session, ErrorCode::InvalidArgument, [&] { return session.set_field(e, type, field, value); });
    };
    refused("Camera", "z_far", true);
    refused("Camera", "colour", 1.0f);
    refused("Nope", "z_far", 1.0f);
    refused("MeshRenderer", "base_color", Vec4{1, 1, 1, 1});  // the entity has none
    refused("Camera", "z_far", kNan);
    refused("Transform", "translation", Vec3{0, kInf, 0});
    REQUIRE(session.set_field(e, "Camera", "z_far", 5.0f).has_value());
    CHECK(session.world().get<scene::Camera>(e)->z_far == 5.0f);
}

TEST_CASE("every edit of a stale entity is refused") {
    EditSession session;
    const Entity gone = destroyed_entity(session);
    const Entity camera = find_named(session, "Camera");
    const auto refused = [&](auto&& edit) { check_refused(session, ErrorCode::NotFound, edit); };
    refused([&] { return session.create_entity(gone); });
    refused([&] { return session.destroy(gone); });
    refused([&] { return session.rename(gone, "x"); });
    refused([&] { return session.reparent(gone, camera); });
    refused([&] { return session.reparent(camera, gone); });
    refused([&] { return session.add_component(gone, "Camera"); });
    refused([&] { return session.remove_component(gone, "Camera"); });
    refused([&] { return session.set_field(gone, "Camera", "z_far", 1.0f); });
    CHECK(session.descendant_count(gone) == 0);
}

TEST_CASE("an edit that changes nothing is not unsaved") {
    const TempFolder folder;
    EditSession session;
    const Entity truck = add_named(session, "truck");
    const Entity wheel = add_named(session, "wheel", truck);
    mark_saved(session, folder);
    CHECK(session.rename(truck, "truck").has_value());
    CHECK(session.set_field(truck, "Transform", "scale", Vec3{1, 1, 1}).has_value());
    CHECK(session.reparent(wheel, truck).has_value());
    CHECK(session.reparent(truck, {}).has_value());
    CHECK_FALSE(session.unsaved());
}

TEST_CASE("each edit marks the scene unsaved") {
    const TempFolder folder;
    EditSession session;
    const Entity truck = add_named(session, "truck");
    const Entity wheel = add_named(session, "wheel");
    mark_saved(session, folder);
    SUBCASE("create_entity") { REQUIRE(session.create_entity().has_value()); }
    SUBCASE("destroy") { REQUIRE(session.destroy(truck).has_value()); }
    SUBCASE("rename") { REQUIRE(session.rename(truck, "lorry").has_value()); }
    SUBCASE("reparent") { REQUIRE(session.reparent(wheel, truck).has_value()); }
    SUBCASE("add_component") { REQUIRE(session.add_component(truck, "Camera").has_value()); }
    SUBCASE("remove_component") {
        REQUIRE(session.remove_component(find_named(session, "Camera"), "Camera").has_value());
    }
    SUBCASE("set_field") { REQUIRE(session.set_field(truck, "Transform", "scale", Vec3{2, 2, 2}).has_value()); }
    SUBCASE("add_cooked_scene") { REQUIRE(session.add_cooked_scene({}, "empty").has_value()); }
    CHECK(session.unsaved());
}

TEST_CASE("a cooked scene is added under one named root") {
    EditSession session;
    assets::SceneData cooked;
    cooked.nodes = {{.name = "truck", .mesh = Guid{1, 2}}, {.name = "wheel", .parent = 0}};
    const auto root = session.add_cooked_scene(cooked, "truck.gltf");
    REQUIRE(root.has_value());
    CHECK(session.world().size() == 4);  // and the camera
    REQUIRE(session.world().alive(*root));
    CHECK(session.world().get<scene::Name>(*root)->value == "truck.gltf");
    CHECK(session.selection() == *root);
    CHECK(session.descendant_count(*root) == 2);
    CHECK(session.world().get<scene::Parent>(find_named(session, "truck"))->entity == *root);
    CHECK_FALSE(text_of(session).empty());  // every entity has an id, or this fails
}

TEST_CASE("save then open gives the same scene") {
    const TempFolder folder;
    const fs::path file = folder.path() / "truck.scene";
    EditSession session;
    add_named(session, "wheel", add_named(session, "truck"));
    CHECK(session.unsaved());
    REQUIRE(session.save(file).has_value());
    CHECK_FALSE(session.unsaved());
    CHECK(session.path() == file);
    CHECK(session.selection().valid());  // saving keeps it

    EditSession other;
    other.select(find_named(other, "Camera"));
    REQUIRE(other.open(file).has_value());
    CHECK(text_of(other) == text_of(session));
    CHECK(other.path() == file);
    CHECK_FALSE(other.unsaved());
    CHECK_FALSE(other.selection().valid());
}

TEST_CASE("a new scene forgets the old one") {
    const TempFolder folder;
    EditSession session;
    add_named(session, "truck");
    mark_saved(session, folder);
    add_named(session, "crate");
    session.new_scene();
    CHECK(session.world().size() == 1);
    CHECK_FALSE(session.unsaved());
    CHECK_FALSE(session.path().has_value());
    CHECK_FALSE(session.selection().valid());
}

TEST_CASE("a failed open changes nothing") {
    const TempFolder folder;
    EditSession session;
    mark_saved(session, folder);
    const Entity truck = add_named(session, "truck");
    const auto path = session.path();

    const fs::path bad = folder.path() / "bad.scene";
    const std::string text = "gengine-scene 1\nentity 1\n";
    REQUIRE(write_file(bad, std::as_bytes(std::span{text})).has_value());
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.open(bad); });
    const auto opened = session.open(bad);
    CHECK_MESSAGE(opened.error().message.contains("bad.scene"), opened.error().message);
    CHECK_MESSAGE(opened.error().message.contains("line 2"), opened.error().message);
    check_refused(session, ErrorCode::NotFound, [&] { return session.open(folder.path() / "none.scene"); });
    CHECK(session.path() == path);
    CHECK(session.selection() == truck);
}

TEST_CASE("a failed save keeps the old file and stays unsaved") {
    const TempFolder folder;
    EditSession session;
    mark_saved(session, folder);
    const fs::path file = folder.path() / "saved.scene";
    const std::string saved = read_text(file).value();
    add_named(session, "truck");
    fs::permissions(folder.path(), fs::perms::owner_read | fs::perms::owner_exec);
    check_refused(session, ErrorCode::IoError, [&] { return session.save(file); });
    check_refused(session, ErrorCode::IoError, [&] { return session.save(folder.path() / "other.scene"); });
    CHECK(session.unsaved());
    CHECK(session.path() == file);
    CHECK(read_text(file).value() == saved);
}

TEST_CASE("names longer than kMaxNameLength are refused") {
    EditSession session;
    const Entity camera = find_named(session, "Camera");
    const std::string longest(assets::kMaxNameLength, 'a');
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.rename(camera, longest + "a"); });
    check_refused(session, ErrorCode::InvalidArgument, [&] { return session.add_cooked_scene({}, longest + "a"); });
    CHECK(session.rename(camera, longest).has_value());
}
