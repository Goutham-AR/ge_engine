#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "gengine/assets/scene_text.hh"

using namespace ge;
using namespace ge::assets;

namespace {
    constexpr std::string_view kScene =
        "gengine-scene 1\n"
        "\n"
        "entity 3f9c2a7b10d4e865\n"
        "  parent 91be04d27c5a1f38\n"
        "  Name\n"
        "    value \"wheel_front\"\n"
        "\n"
        "entity 91be04d27c5a1f38\n"
        "  Name\n"
        "    value \"truck\"\n";

    std::string replaced(std::string text, std::string_view from, std::string_view to) {
        for (auto at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size())) {
            text.replace(at, from.size(), to);
        }
        return text;
    }
}  // namespace

TEST_CASE("parsing and writing gives identical bytes") {
    const auto scene = parse_scene_text(kScene);
    REQUIRE_MESSAGE(scene.has_value(), scene.error().message);
    CHECK(write_scene_text(*scene) == kScene);
}

TEST_CASE("parsed entities keep their names, values and lines") {
    const auto scene = parse_scene_text(kScene);
    REQUIRE(scene.has_value());
    REQUIRE(scene->entities.size() == 2);
    const SceneTextEntity& wheel = scene->entities[0];
    CHECK(wheel.id == 0x3f9c2a7b10d4e865);
    CHECK(wheel.parent == 0x91be04d27c5a1f38);
    CHECK(wheel.line == 3);
    REQUIRE(wheel.components.size() == 1);
    CHECK(wheel.components[0].type == "Name");
    CHECK(wheel.components[0].line == 5);
    REQUIRE(wheel.components[0].fields.size() == 1);
    CHECK(wheel.components[0].fields[0].name == "value");
    CHECK(wheel.components[0].fields[0].value == "\"wheel_front\"");
    CHECK(wheel.components[0].fields[0].line == 6);
    CHECK(scene->entities[1].parent == 0);
}

TEST_CASE("entities are written in the order of their ids") {
    SceneText scene;
    scene.entities = {{.id = 2}, {.id = 0xffffffffffffffff}, {.id = 1}};
    CHECK(write_scene_text(scene) ==
          "gengine-scene 1\n\nentity 0000000000000001\n\nentity 0000000000000002\n\nentity ffffffffffffffff\n");
}

TEST_CASE("an empty scene is only the header") {
    CHECK(write_scene_text({}) == "gengine-scene 1\n");
    CHECK(parse_scene_text("gengine-scene 1\n").value().entities.empty());
}

TEST_CASE("CRLF, blank lines and a missing final newline are accepted") {
    std::string text = replaced(std::string{kScene}, "\n", "\r\n");
    text = replaced(text, "  Name\r\n", "  Name\r\n\r\n   \r\n");
    text.resize(text.size() - 2);
    const auto scene = parse_scene_text(text);
    REQUIRE_MESSAGE(scene.has_value(), scene.error().message);
    CHECK(write_scene_text(*scene) == kScene);
}

TEST_CASE("malformed scenes name the line") {
    struct Row {
        std::string_view what;
        std::string text;
        std::string_view line;
    };
    const std::string head = "gengine-scene 1\n";
    const std::string one = head + "entity 0000000000000001\n";
    const std::vector<Row> rows{
        {"empty file", "", "line 1:"},
        {"wrong header", "scene 1\n", "line 1:"},
        {"unknown version", "gengine-scene 2\n", "line 1:"},
        {"id 0", head + "entity 0000000000000000\n", "line 2:"},
        {"short id", head + "entity 1\n", "line 2:"},
        {"id with a letter outside a-f", head + "entity 000000000000000g\n", "line 2:"},
        {"text after the id", head + "entity 0000000000000001 x\n", "line 2:"},
        {"something other than an entity", head + "entities\n", "line 2:"},
        {"duplicate entity", one + "\nentity 0000000000000001\n", "line 4:"},
        {"duplicate component", one + "  Name\n  Name\n", "line 4:"},
        {"duplicate field", one + "  Name\n    value \"a\"\n    value \"b\"\n", "line 5:"},
        {"parent not in the file", one + "  parent 0000000000000002\n", "line 3:"},
        {"parent 0", one + "  parent 0000000000000000\n", "line 3:"},
        {"two parents", one + "  parent 0000000000000001\n  parent 0000000000000001\n", "line 4:"},
        {"its own parent", one + "  parent 0000000000000001\n", "line 3:"},
        {"a parent cycle of two",
         one + "  parent 0000000000000002\nentity 0000000000000002\n  parent 0000000000000001\n", "line 3:"},
        {"tab indentation", one + "\tName\n", "line 3:"},
        {"three spaces", one + "   Name\n", "line 3:"},
        {"six spaces", one + "  Name\n      value 1\n", "line 4:"},
        {"component before any entity", head + "  Name\n", "line 2:"},
        {"field before any component", one + "    value 1\n", "line 3:"},
        {"field without a value", one + "  Name\n    value\n", "line 4:"},
        {"field with an empty value", one + "  Name\n    value \n", "line 4:"},
        {"text after a component name", one + "  Name x\n", "line 3:"},
    };
    for (const Row& row : rows) {
        CAPTURE(row.what);
        const auto scene = parse_scene_text(row.text);
        REQUIRE_FALSE(scene.has_value());
        CHECK(scene.error().code == ErrorCode::InvalidArgument);
        CHECK_MESSAGE(scene.error().message.starts_with(row.line), scene.error().message);
    }
}

TEST_CASE("values use the shortest exact text") {
    CHECK(format_value(0.1f) == "0.1");
    CHECK(format_value(1.0f) == "1");
    CHECK(format_value(Vec3{0, 0.43f, 1.2f}) == "0 0.43 1.2");
    CHECK(format_value(Quat{0, 0, 0, 1}) == "0 0 0 1");
    CHECK(format_value(7U) == "7");
    CHECK(format_value(true) == "true");
    CHECK(format_value(Guid{0x5d0c7be2a94f4c1e, 0x8b3a6f0d12e47c90}) == "5d0c7be2a94f4c1e8b3a6f0d12e47c90");
    CHECK(format_value(std::string{"a \"b\"\\\n\t"}) == R"("a \"b\"\\\n\t")");
}

TEST_CASE("values round-trip exactly") {
    using Limits = std::numeric_limits<f32>;
    const std::vector<FieldValue> values{Limits::min(),
                                         Limits::max(),
                                         Limits::lowest(),
                                         Limits::denorm_min(),
                                         1.0f / 3.0f,
                                         16777217.0f,
                                         Vec3{1e-7f, -2.5f, 1e20f},
                                         Vec4{1, 2, 3, 4},
                                         Quat{0.1f, 0.2f, 0.3f, 0.9f},
                                         0U,
                                         std::numeric_limits<u32>::max(),
                                         true,
                                         false,
                                         Guid{},
                                         Guid::generate(),
                                         std::string{},
                                         std::string{"\xF0\x9F\x9A\x9A ##1 \r end\\"}};
    for (const FieldValue& value : values) {
        const std::string text = format_value(value);
        CAPTURE(text);
        const auto parsed = parse_value(kind_of(value), text);
        REQUIRE_MESSAGE(parsed.has_value(), parsed.error().message);
        CHECK(equal(*parsed, value));
    }
    CHECK(format_value(parse_value(FieldKind::F32, "-0").value()) == "-0");
}

TEST_CASE("malformed values are refused") {
    struct Row {
        FieldKind kind;
        std::string_view text;
    };
    const std::vector<Row> rows{
        {FieldKind::F32, ""},
        {FieldKind::F32, "nan"},
        {FieldKind::F32, "inf"},
        {FieldKind::F32, "1e50"},
        {FieldKind::F32, "0x10"},
        {FieldKind::F32, "1.0f"},
        {FieldKind::F32, " 1"},
        {FieldKind::F32, "1 2"},
        {FieldKind::F32, "1,5"},
        {FieldKind::F32, "-"},
        {FieldKind::Vec3, "1 2"},
        {FieldKind::Vec3, "1 2 3 4"},
        {FieldKind::Vec3, "1  2 3"},
        {FieldKind::Vec3, "1 2 3 "},
        {FieldKind::Quat, "0 0 0"},
        {FieldKind::Vec4, "1 2 3 x"},
        {FieldKind::U32, "-1"},
        {FieldKind::U32, "4294967296"},
        {FieldKind::U32, "1.5"},
        {FieldKind::U32, ""},
        {FieldKind::Bool, "yes"},
        {FieldKind::Bool, "1"},
        {FieldKind::String, "crate"},
        {FieldKind::String, "\""},
        {FieldKind::String, "\"a"},
        {FieldKind::String, R"("a\q")"},
        {FieldKind::String, R"("a\")"},
        {FieldKind::String, R"("a" b)"},
        {FieldKind::Guid, "5d0c7be2a94f4c1e8b3a6f0d12e47c9"},
    };
    for (const Row& row : rows) {
        CAPTURE(row.text);
        const auto parsed = parse_value(row.kind, row.text);
        REQUIRE_FALSE(parsed.has_value());
        CHECK(parsed.error().code == ErrorCode::InvalidArgument);
    }
}
