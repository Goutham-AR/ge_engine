#include <doctest/doctest.h>
#include <imgui.h>

#include <string>
#include <vector>

#include "gengine/scene/components.hh"
#include "hierarchy_panel.hh"
#include "panel_fixture.hh"

using namespace ge;
using namespace ge::editor;
using scene::Entity;

namespace {
    Entity spawn(scene::World& world, const char* name, u64 id, Entity parent = {}) {
        const Entity e = world.create();
        world.add<scene::Name>(e, name);
        world.add<scene::PersistentId>(e, id);
        if (parent.valid()) {
            world.add<scene::Parent>(e, parent);
        }
        return e;
    }
}  // namespace

TEST_CASE("rows follow the hierarchy and sort siblings by name, then id") {
    scene::World world;
    const Entity truck = spawn(world, "truck", 1);
    const Entity wheel_high = spawn(world, "wheel", 9, truck);
    const Entity wheel_low = spawn(world, "wheel", 3, truck);
    const Entity body = spawn(world, "body", 5, truck);
    const Entity bolt = spawn(world, "bolt", 6, wheel_low);
    const Entity crate = spawn(world, "crate", 7);

    const auto rows = tree_rows(world);
    const std::vector<Entity> expected{crate, truck, body, wheel_low, bolt, wheel_high};
    const std::vector<u32> depths{0, 0, 1, 1, 2, 1};
    REQUIRE(rows.size() == expected.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CAPTURE(i);
        CHECK(rows[i].entity == expected[i]);
        CHECK(rows[i].depth == depths[i]);
        CHECK(rows[i].has_children == (rows[i].entity == truck || rows[i].entity == wheel_low));
    }
}

TEST_CASE("a child of a destroyed parent is shown as a root") {
    scene::World world;
    const Entity parent = spawn(world, "parent", 1);
    const Entity child = spawn(world, "child", 2, parent);
    world.destroy(parent);
    const auto rows = tree_rows(world);
    REQUIRE(rows.size() == 1);
    CHECK(rows[0].entity == child);
    CHECK(rows[0].depth == 0);
}

TEST_CASE("an unnamed entity is still shown") {
    scene::World world;
    spawn(world, "", 1);
    const auto rows = tree_rows(world);
    REQUIRE(rows.size() == 1);
    CHECK(rows[0].label == "(unnamed)");
}

TEST_CASE("a name with line breaks stays on one line") {
    scene::World world;
    spawn(world, "two\nlines\there", 1);
    const auto rows = tree_rows(world);
    REQUIRE(rows.size() == 1);
    CHECK(rows[0].label == "two lines here");
}

TEST_CASE("names containing ## are drawn in full") {
    PanelFixture ui;
    const Entity b = add_named(ui.session, "a##b");
    const Entity c = add_named(ui.session, "a##c");
    ui.frames(2);
    CHECK_MESSAGE(ui.text.contains("a##b"), ui.text);
    CHECK_MESSAGE(ui.text.contains("a##c"), ui.text);
    CHECK(ui.click_row(b) > 0.0f);
    CHECK(ui.click_row(c) > 0.0f);
}

TEST_CASE("Delete and Backspace delete the selection") {
    PanelFixture ui;
    const Entity crate = add_named(ui.session, "crate");
    ui.frames(2);
    SUBCASE("Delete") { ui.press(ImGuiKey_Delete); }
    SUBCASE("Backspace") { ui.press(ImGuiKey_Backspace); }
    CHECK_FALSE(ui.session.world().alive(crate));
    CHECK(ui.session.world().size() == 1);
}

TEST_CASE("Delete and Backspace while renaming edit the text only") {
    PanelFixture ui;
    const Entity crate = add_named(ui.session, "crate");
    const Entity other = add_named(ui.session, "other");
    ui.start_rename(crate);
    ui.press(ImGuiKey_End);
    ui.press(ImGuiKey_Backspace);
    ui.press(ImGuiKey_Home);
    ui.press(ImGuiKey_Delete);
    ui.press(ImGuiKey_Enter);
    ui.frames(2);
    REQUIRE(ui.session.world().alive(crate));
    CHECK(ui.session.world().alive(other));
    CHECK(ui.name_of(crate) == "rat");
}

TEST_CASE("renaming ends with Escape, Enter or a click elsewhere") {
    PanelFixture ui;
    const Entity crate = add_named(ui.session, "crate");
    const Entity other = add_named(ui.session, "other");
    ui.start_rename(crate);
    ui.type("box");  // the old name is selected, so typing replaces it
    std::string expected = "box";
    SUBCASE("Enter applies") { ui.press(ImGuiKey_Enter); }
    SUBCASE("a click elsewhere applies") { CHECK(ui.click_row(other) > 0.0f); }
    SUBCASE("Escape cancels") {
        ui.press(ImGuiKey_Escape);
        expected = "crate";
    }
    ui.frames(3);
    CHECK(ui.name_of(crate) == expected);
    CHECK(ui.name_of(other) == "other");
    CHECK_FALSE(ImGui::GetIO().WantTextInput);
}

TEST_CASE("a rename is applied when its row disappears while typing") {
    PanelFixture ui;
    const Entity crate = add_named(ui.session, "crate");
    ui.start_rename(crate);
    ui.type("box");
    ui.context.frame();  // the panel is hidden: another tab is in front
    ui.context.frame();
    ui.frames(3);
    CHECK(ui.name_of(crate) == "box");
    CHECK_FALSE(ImGui::GetIO().WantTextInput);
}

TEST_CASE("dragging a row onto another reparents it, onto empty space makes it a root") {
    PanelFixture ui;
    const Entity crate = add_named(ui.session, "crate");
    const Entity truck = add_named(ui.session, "truck");
    const f32 crate_y = ui.click_row(crate);
    const f32 truck_y = ui.click_row(truck);
    REQUIRE(crate_y > 0.0f);
    REQUIRE(truck_y > 0.0f);
    const auto drag = [&](f32 from, f32 to) {
        ui.move(PanelFixture::kHierarchyX, from);
        ui.button(true);
        ui.move(PanelFixture::kHierarchyX, (from + to) / 2.0f);
        ui.move(PanelFixture::kHierarchyX, to);
        ui.frame();
        ui.button(false);
        ui.frame();
    };
    drag(crate_y, truck_y);
    REQUIRE(ui.session.world().has<scene::Parent>(crate));
    CHECK(ui.session.world().get<scene::Parent>(crate)->entity == truck);

    ui.session.select({});
    ui.frame();
    ui.session.select(crate);  // selecting a row opens its parents
    ui.frames(3);
    const f32 child_y = ui.click_row(crate);
    REQUIRE(child_y > 0.0f);
    drag(child_y, 600.0f);
    CHECK_FALSE(ui.session.world().has<scene::Parent>(crate));
}

TEST_CASE("deleting an entity with children asks first") {
    PanelFixture ui;
    const Entity truck = add_named(ui.session, "truck");
    const Entity wheel = add_named(ui.session, "wheel", truck);
    ui.session.select(truck);
    ui.frames(2);
    ui.press(ImGuiKey_Delete);
    ui.frames(3);
    CHECK(ui.session.world().alive(truck));
    CHECK_MESSAGE(ui.text.contains("Delete truck and its 1 descendant?"), ui.text);

    ui.press(ImGuiKey_Delete);  // the dialog is open: nothing more is requested
    CHECK(ui.session.world().alive(truck));

    ui.press(ImGuiKey_Escape);
    ui.frames(3);
    CHECK_FALSE(ui.prompt.waiting());
    CHECK_FALSE(ui.text.contains("descendant"));
    CHECK(ui.session.world().alive(wheel));
}
