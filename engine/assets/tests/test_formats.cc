#include <doctest/doctest.h>

#include <cstring>
#include <limits>
#include <vector>

#include "gengine/assets/formats.hh"

using namespace ge;
using namespace ge::assets;

namespace {
    MeshData sample_mesh() {
        MeshData mesh;
        mesh.vertices = {
            MeshVertex{.position = {0, 0, 0}, .normal = {0, 0, 1}, .uv = {0, 0}},
            MeshVertex{.position = {1, 0, 0}, .normal = {0, 0, 1}, .uv = {1, 0}},
            MeshVertex{.position = {0, 1, 0}, .normal = {0, 0, 1}, .uv = {0, 1}},
        };
        mesh.indices = {0, 1, 2};
        mesh.bounds = Aabb{.min = {0, 0, 0}, .max = {1, 1, 0}};
        return mesh;
    }

    TextureData sample_texture() {
        TextureData tex{.width = 2, .height = 1, .srgb = true, .rgba8 = {}};
        for (u8 b : {u8{255}, u8{0}, u8{0}, u8{255}, u8{0}, u8{255}, u8{0}, u8{128}}) {
            tex.rgba8.push_back(std::byte{b});
        }
        return tex;
    }

    SceneData sample_scene() {
        SceneData scene;
        scene.nodes.push_back(SceneNode{.name = "root", .parent = -1, .translation = {1, 2, 3}});
        SceneNode child{.name = "child", .parent = 0};
        child.mesh = Guid{1, 2};
        child.texture = Guid{3, 4};
        child.base_color = Vec4{0.5f, 0.25f, 1, 1};
        child.metallic = 0.75f;
        child.roughness = 0.25f;
        child.rotation = Quat{0, 0.7071068f, 0, 0.7071068f};
        child.scale = Vec3{2, 2, 2};
        scene.nodes.push_back(child);
        return scene;
    }

    template <typename Deserialize>
    void check_every_truncation_fails(const std::vector<std::byte>& bytes, Deserialize deserialize) {
        for (std::size_t len = 0; len < bytes.size(); ++len) {
            const auto result = deserialize(std::span<const std::byte>{bytes.data(), len});
            REQUIRE_FALSE(result.has_value());
            CHECK(result.error().code == ErrorCode::InvalidArgument);
        }
    }

    void patch_u32(std::vector<std::byte>& bytes, std::size_t offset, u32 value) {
        std::memcpy(bytes.data() + offset, &value, sizeof(value));
    }

    SceneText sample_world() {
        SceneText world;
        world.entities.push_back(
            {.id = 1, .components = {{.type = "Health", .fields = {{.name = "points", .value = "4.5"}}}}});
        world.entities.push_back({.id = 2, .parent = 1, .components = {{.type = "Tag"}}});
        return world;
    }
}  // namespace

TEST_CASE("mesh, texture and scene round-trip through serialize") {
    const MeshData mesh = sample_mesh();
    const auto mesh_back = deserialize_mesh(serialize(mesh));
    REQUIRE(mesh_back.has_value());
    REQUIRE(mesh_back->vertices.size() == 3);
    CHECK(mesh_back->vertices[1].position == Vec3{1, 0, 0});
    CHECK(mesh_back->vertices[2].uv == Vec2{0, 1});
    CHECK(mesh_back->indices == mesh.indices);
    CHECK(mesh_back->bounds.max == Vec3{1, 1, 0});

    const TextureData tex = sample_texture();
    const auto tex_back = deserialize_texture(serialize(tex));
    REQUIRE(tex_back.has_value());
    CHECK(tex_back->width == 2);
    CHECK(tex_back->height == 1);
    CHECK(tex_back->srgb);
    CHECK(tex_back->rgba8 == tex.rgba8);

    const SceneData scene = sample_scene();
    const auto scene_back = deserialize_scene(serialize(scene));
    REQUIRE(scene_back.has_value());
    REQUIRE(scene_back->nodes.size() == 2);
    CHECK(scene_back->nodes[0].name == "root");
    CHECK(scene_back->nodes[0].translation == Vec3{1, 2, 3});
    CHECK(scene_back->nodes[1].parent == 0);
    CHECK(scene_back->nodes[1].mesh == Guid{1, 2});
    CHECK(scene_back->nodes[1].texture == Guid{3, 4});
    CHECK(scene_back->nodes[1].base_color == Vec4{0.5f, 0.25f, 1, 1});
    CHECK(scene_back->nodes[1].metallic == 0.75f);
    CHECK(scene_back->nodes[1].roughness == 0.25f);
    CHECK(approx_equal(scene_back->nodes[1].rotation, Quat{0, 0.7071068f, 0, 0.7071068f}));
    CHECK(scene_back->nodes[1].scale == Vec3{2, 2, 2});
}

TEST_CASE("version 1 scene nodes end at base color and load as rough dielectrics") {
    auto scene = sample_scene();
    scene.nodes.erase(scene.nodes.begin());
    scene.nodes.front().parent = -1;
    auto bytes = serialize(scene);
    patch_u32(bytes, 4, 1);
    bytes.resize(bytes.size() - 2 * sizeof(f32));
    const auto legacy = deserialize_scene(bytes);
    REQUIRE(legacy.has_value());
    REQUIRE(legacy->nodes.size() == 1);
    CHECK(legacy->nodes.front().base_color == scene.nodes.front().base_color);
    CHECK(legacy->nodes.front().metallic == 0.0f);
    CHECK(legacy->nodes.front().roughness == 1.0f);
    check_every_truncation_fails(bytes, deserialize_scene);
    bytes.push_back(std::byte{0});
    CHECK_FALSE(deserialize_scene(bytes).has_value());
}

TEST_CASE("invalid material factors are rejected") {
    auto scene = sample_scene();
    scene.nodes.front().metallic = -0.1f;
    CHECK_FALSE(deserialize_scene(serialize(scene)).has_value());
    scene.nodes.front().metallic = 0;
    scene.nodes.front().roughness = std::numeric_limits<f32>::quiet_NaN();
    CHECK_FALSE(deserialize_scene(serialize(scene)).has_value());
    scene.nodes.front().roughness = 1.1f;
    CHECK_FALSE(deserialize_scene(serialize(scene)).has_value());
}

TEST_CASE("serialization is deterministic") {
    CHECK(serialize(sample_mesh()) == serialize(sample_mesh()));
    CHECK(serialize(sample_scene()) == serialize(sample_scene()));
}

TEST_CASE("truncated, wrong-magic and wrong-version files are rejected") {
    check_every_truncation_fails(serialize(sample_mesh()), deserialize_mesh);
    check_every_truncation_fails(serialize(sample_texture()), deserialize_texture);
    check_every_truncation_fails(serialize(sample_scene()), deserialize_scene);

    auto mesh = serialize(sample_mesh());
    mesh[0] = std::byte{'X'};
    CHECK(deserialize_mesh(mesh).error().code == ErrorCode::InvalidArgument);

    auto tex = serialize(sample_texture());
    patch_u32(tex, 4, 2);  // version 2
    CHECK(deserialize_texture(tex).error().code == ErrorCode::InvalidArgument);

    // A scene file is not a mesh file.
    CHECK(deserialize_mesh(serialize(sample_scene())).error().code == ErrorCode::InvalidArgument);

    auto trailing = serialize(sample_mesh());
    trailing.push_back(std::byte{0});
    CHECK(deserialize_mesh(trailing).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("an element count larger than the file is rejected without allocating it") {
    auto mesh = serialize(sample_mesh());
    patch_u32(mesh, 8, 0xFFFFFFFFU);  // vertex count follows the 8-byte header
    CHECK(deserialize_mesh(mesh).error().code == ErrorCode::InvalidArgument);

    auto tex = serialize(sample_texture());
    patch_u32(tex, 8, 0xFFFFFFFFU);   // width
    patch_u32(tex, 12, 0xFFFFFFFFU);  // height
    CHECK(deserialize_texture(tex).error().code == ErrorCode::InvalidArgument);

    auto scene = serialize(sample_scene());
    patch_u32(scene, 8, 0xFFFFFFFFU);  // node count
    CHECK(deserialize_scene(scene).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("invalid content is rejected") {
    MeshData bad_index = sample_mesh();
    bad_index.indices[2] = 3;
    CHECK(deserialize_mesh(serialize(bad_index)).error().code == ErrorCode::InvalidArgument);

    MeshData not_triangles = sample_mesh();
    not_triangles.indices.push_back(0);
    CHECK(deserialize_mesh(serialize(not_triangles)).error().code == ErrorCode::InvalidArgument);

    TextureData short_pixels = sample_texture();
    short_pixels.width = 3;  // claims 12 bytes, holds 8
    CHECK(deserialize_texture(serialize(short_pixels)).error().code == ErrorCode::InvalidArgument);

    SceneData forward_parent = sample_scene();
    forward_parent.nodes[0].parent = 1;
    CHECK(deserialize_scene(serialize(forward_parent)).error().code == ErrorCode::InvalidArgument);

    SceneData self_parent = sample_scene();
    self_parent.nodes[1].parent = 1;
    CHECK(deserialize_scene(serialize(self_parent)).error().code == ErrorCode::InvalidArgument);

    SceneData long_name = sample_scene();
    long_name.nodes[0].name = std::string(4097, 'n');
    CHECK(deserialize_scene(serialize(long_name)).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("a world round-trips with its fields as text") {
    const auto read = deserialize_world(serialize(sample_world()));
    REQUIRE(read.has_value());
    CHECK(write_scene_text(*read) == write_scene_text(sample_world()));
    REQUIRE(read->entities.size() == 2);
    CHECK(read->entities[1].parent == 1);
    CHECK(read->entities[0].components.at(0).fields.at(0).value == "4.5");
}

TEST_CASE("a damaged world is rejected") {
    auto bytes = serialize(sample_world());
    bytes.resize(bytes.size() / 2);
    CHECK(deserialize_world(bytes).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("a script round-trips, even an empty one") {
    const auto read = deserialize_script(serialize(ScriptData{.name = "scripts/a.ts", .code = "let a = 1;\n"}));
    REQUIRE(read.has_value());
    CHECK(read->name == "scripts/a.ts");
    CHECK(read->code == "let a = 1;\n");
    CHECK(deserialize_script(serialize(ScriptData{.name = "e.ts"})).value().code.empty());
}

TEST_CASE("texture dimensions that overflow the byte count are rejected") {
    // 2^31 x 2^31 x 4 bytes is exactly 2^64, which wraps to 0 in 64-bit arithmetic: with no pixel bytes
    // in the file, a naive size check would accept it.
    TextureData empty{.width = 1, .height = 1, .srgb = true, .rgba8 = std::vector<std::byte>(4)};
    auto bytes = serialize(empty);
    bytes.resize(bytes.size() - 4);  // drop the pixel payload
    patch_u32(bytes, 8, 0x80000000U);
    patch_u32(bytes, 12, 0x80000000U);
    CHECK(deserialize_texture(bytes).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("zero-sized and oversized textures are rejected") {
    TextureData zero{.width = 0, .height = 4, .srgb = true, .rgba8 = {}};
    CHECK(deserialize_texture(serialize(zero)).error().code == ErrorCode::InvalidArgument);
    auto bytes = serialize(TextureData{.width = 1, .height = 1, .srgb = true, .rgba8 = std::vector<std::byte>(4)});
    patch_u32(bytes, 8, kMaxTextureExtent + 1);
    CHECK(deserialize_texture(bytes).error().code == ErrorCode::InvalidArgument);
}

TEST_CASE("only glTF scenes write a version 2 header") {
    const auto version = [](const std::vector<std::byte>& bytes) {
        u32 value = 0;
        std::memcpy(&value, bytes.data() + 4, sizeof(value));
        return value;
    };
    CHECK(version(serialize(sample_scene())) == 2);
    CHECK(version(serialize(sample_mesh())) == 1);
    CHECK(version(serialize(sample_texture())) == 1);
    CHECK(version(serialize(sample_world())) == 1);
    CHECK(version(serialize(ScriptData{})) == 1);
}

TEST_CASE("every format rejects a flipped magic byte and unknown versions") {
    for (const auto& bytes : {serialize(sample_mesh()), serialize(sample_texture()), serialize(sample_scene()),
                              serialize(ScriptData{.name = "a.ts", .code = "1;"}), serialize(sample_world())}) {
        auto flipped = bytes;
        flipped[1] = std::byte{'?'};
        auto versioned = bytes;
        patch_u32(versioned, 4, 3);
        for (const auto& candidate : {flipped, versioned}) {
            CHECK_FALSE(deserialize_mesh(candidate).has_value());
            CHECK_FALSE(deserialize_texture(candidate).has_value());
            CHECK_FALSE(deserialize_scene(candidate).has_value());
            CHECK_FALSE(deserialize_world(candidate).has_value());
            CHECK_FALSE(deserialize_script(candidate).has_value());
        }
    }
}
