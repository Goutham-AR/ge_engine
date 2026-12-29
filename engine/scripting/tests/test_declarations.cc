#include <doctest/doctest.h>

#include <array>
#include <string>

#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"
#include "gengine/scripting/declarations.hh"

using namespace ge;

namespace {
    struct Kinds {
        f32 a = 0;
        u32 b = 0;
        bool c = false;
        Vec3 d;
        Vec4 e;
        Quat f;
        std::string g;
        Guid h;
    };
    struct Tag {};
}  // namespace

TEST_CASE("declarations list every component with typed fields") {
    scene::register_components();
    scene::register_component<Kinds>("game::Kinds")
        .field("a", &Kinds::a)
        .field("b", &Kinds::b)
        .field("c", &Kinds::c)
        .field("d", &Kinds::d)
        .field("e", &Kinds::e)
        .field("f", &Kinds::f)
        .field("g", &Kinds::g)
        .field("h", &Kinds::h);
    scene::register_component<Tag>("Tag");
    const std::string text = scripting::script_declarations(scene::component_types());
    CHECK(text.contains("declare module \"gengine\" {"));
    CHECK(text.contains("        Transform: { translation: Vec3; rotation: Quat; scale: Vec3 };\n"));
    CHECK(
        text.contains("        \"game::Kinds\": { a: number; b: number; c: boolean; d: Vec3; e: Vec4; f: Quat; "
                      "g: string; h: Guid };\n"));
    CHECK(text.contains("        Tag: {};\n"));
    CHECK(text.contains("export function findEntity(name: string): Entity | undefined;"));
    CHECK(text.ends_with("};\n"));
}
