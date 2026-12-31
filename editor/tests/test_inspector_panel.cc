#include <doctest/doctest.h>
#include <imgui.h>

#include <string>
#include <vector>

#include "gengine/assets/manifest.hh"
#include "gengine/core/math/common.hh"
#include "gengine/scene/components.hh"
#include "inspector_panel.hh"
#include "panel_fixture.hh"

using namespace ge;
using namespace ge::editor;
using scene::Entity;

TEST_CASE("asset choices are filtered by type and sorted by source") {
    const std::vector<assets::ManifestEntry> entries{
        {.guid = Guid{1, 1}, .type = assets::AssetType::Mesh, .source = "truck.gltf#mesh1"},
        {.guid = Guid{2, 2}, .type = assets::AssetType::Texture, .source = "paint.png"},
        {.guid = Guid{3, 3}, .type = assets::AssetType::Mesh, .source = "crate.gltf#mesh0"},
        {.guid = Guid{4, 4}, .type = assets::AssetType::Scene, .source = "truck.gltf"},
    };
    const auto meshes = asset_choices(entries, assets::AssetType::Mesh);
    REQUIRE(meshes.size() == 2);
    CHECK(meshes[0].label == "crate.gltf#mesh0");
    CHECK(meshes[0].guid == Guid{3, 3});
    CHECK(meshes[1].label == "truck.gltf#mesh1");
    CHECK(asset_choices(entries, assets::AssetType::Texture).size() == 1);
}

TEST_CASE("an asset field offers the type that its hint names") {
    CHECK(asset_type_of_hint("asset:mesh") == assets::AssetType::Mesh);
    CHECK(asset_type_of_hint("asset:texture") == assets::AssetType::Texture);
    CHECK(asset_type_of_hint("asset:script") == assets::AssetType::Script);
    CHECK_FALSE(asset_type_of_hint("asset:sound").has_value());
    CHECK_FALSE(asset_type_of_hint("").has_value());
}

TEST_CASE("typed angles stay while nothing else changes the rotation") {
    const Entity a{.index = 1, .generation = 1};
    const Entity b{.index = 2, .generation = 1};
    const Vec3 typed{0, 270, 0};
    RotationEditor editor;
    const Quat rotation = editor.edited(a, typed);
    CHECK(approx_equal(rotation, from_euler({0, radians(270.0f), 0}), 1e-5f));
    CHECK(editor.degrees_for(a, rotation) == typed);

    CHECK(approx_equal(editor.degrees_for(b, rotation), Vec3{0, -90, 0}, 1e-2f));
    const Quat other = from_euler({0, radians(30.0f), 0});
    CHECK(approx_equal(editor.degrees_for(a, other), Vec3{0, 30, 0}, 1e-2f));
}

TEST_CASE("every panel draws an empty scene, a full scene and a missing asset") {
    PanelFixture ui;
    ui.assets = {{.guid = Guid{1, 1}, .type = assets::AssetType::Mesh, .source = "truck.gltf#mesh0"}};
    std::string expected;
    SUBCASE("empty") {
        REQUIRE(ui.session.destroy(find_named(ui.session, "Camera")).has_value());
        expected = "0 entities";
    }
    SUBCASE("nothing selected") { expected = "Nothing selected"; }
    SUBCASE("camera") {
        ui.session.select(find_named(ui.session, "Camera"));
        expected = "fov_y_radians";
    }
    SUBCASE("mesh") {
        const Entity crate = add_named(ui.session, "crate");
        REQUIRE(ui.session.add_component(crate, "MeshRenderer").has_value());
        REQUIRE(ui.session.set_field(crate, "MeshRenderer", "mesh", Guid{1, 1}).has_value());
        expected = "truck.gltf#mesh0";
    }
    SUBCASE("missing asset") {
        const Entity crate = add_named(ui.session, "crate");
        REQUIRE(ui.session.add_component(crate, "MeshRenderer").has_value());
        REQUIRE(ui.session.set_field(crate, "MeshRenderer", "mesh", Guid{0xdead, 0xbeef}).has_value());
        expected = "missing " + to_string(Guid{0xdead, 0xbeef});
    }
    const std::string before = text_of(ui.session);
    const Entity selection = ui.session.selection();
    ui.frames(5);
    CHECK_MESSAGE(ui.text.contains(expected), ui.text);
    CHECK(ui.errors.empty());
    CHECK(text_of(ui.session) == before);  // drawing alone edits nothing
    CHECK(ui.session.selection() == selection);
}

TEST_CASE("the inspector exposes both material factors") {
    PanelFixture ui;
    const Entity crate = add_named(ui.session, "crate");
    REQUIRE(ui.session.add_component(crate, "MeshRenderer").has_value());
    REQUIRE(ui.session.set_field(crate, "MeshRenderer", "metallic", 0.25f).has_value());
    REQUIRE(ui.session.set_field(crate, "MeshRenderer", "roughness", 0.75f).has_value());
    ui.frames(3);
    CHECK_MESSAGE(ui.text.contains("metallic"), ui.text);
    CHECK_MESSAGE(ui.text.contains("roughness"), ui.text);
    CHECK(ui.session.world().get<scene::MeshRenderer>(crate)->metallic == 0.25f);
    CHECK(ui.session.world().get<scene::MeshRenderer>(crate)->roughness == 0.75f);
}

TEST_CASE("text typed in the inspector is kept when another entity is clicked") {
    PanelFixture ui;
    const Entity crate = add_named(ui.session, "crate");
    const Entity other = add_named(ui.session, "other");
    const f32 other_y = ui.click_row(other);
    REQUIRE(ui.click_row(crate) > 0.0f);
    f32 field_y = 30.0f;  // the name is the first text field
    while (field_y < 200.0f && ImGui::GetMouseCursor() != ImGuiMouseCursor_TextInput) {
        field_y += 8.0f;
        ui.move(PanelFixture::kInspectorX, field_y);
        ui.frame();
    }
    ui.click(PanelFixture::kInspectorX, field_y);
    ui.frame();
    REQUIRE(ImGui::GetIO().WantTextInput);
    ui.type("X");
    ui.press(ImGuiKey_Backspace);
    ui.type("Y");
    ui.click(PanelFixture::kHierarchyX, other_y);
    ui.frames(2);
    CHECK(ui.session.selection() == other);
    REQUIRE(ui.session.world().alive(crate));
    CHECK_MESSAGE(ui.name_of(crate).contains('Y'), ui.name_of(crate));
    CHECK(ui.name_of(other) == "other");
}

TEST_CASE("the status bar shows the file, the count and the latest error") {
    const TempFolder folder;
    PanelFixture ui;
    ui.frame();
    CHECK_MESSAGE(ui.text.contains("Untitled"), ui.text);
    CHECK_FALSE(ui.text.contains("Untitled*"));
    CHECK_MESSAGE(ui.text.contains("1 entity"), ui.text);
    add_named(ui.session, "crate");
    ui.status.set_error("mesh not found");
    ui.frame();
    CHECK_MESSAGE(ui.text.contains("Untitled*"), ui.text);
    CHECK_MESSAGE(ui.text.contains("2 entities"), ui.text);
    CHECK_MESSAGE(ui.text.contains("mesh not found"), ui.text);
    REQUIRE(ui.session.save(folder.path() / "level1.scene").has_value());
    CHECK(scene_title(ui.session) == "level1.scene");
}
