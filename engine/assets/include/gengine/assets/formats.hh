#pragma once

// Cooked binary formats. Every file starts with { char magic[4]; u32 version; } in host
// (little-endian) layout. Deserialisers validate every count against the bytes actually present
// before allocating, and reject trailing bytes.

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gengine/assets/scene_text.hh"
#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"
#include "gengine/core/math/bounds.hh"
#include "gengine/core/math/quat.hh"
#include "gengine/core/math/vec.hh"
#include "gengine/core/types.hh"

namespace ge::assets {
    // Scene is what a glTF file contains; World is an editor scene (.scene), which can hold any component.
    enum class AssetType : u8 { Mesh, Texture, Scene, World, Script };

    // "mesh", "texture", "scene", "world", "script".
    std::string_view to_string(AssetType type);
    // "gmesh", "gtex", "gscene", "gworld", "gscript".
    std::string_view extension(AssetType type);

    inline constexpr u32 kFormatVersion = 1;
    inline constexpr u32 kSceneFormatVersion = 2;  // adds metallic and roughness to each node
    inline constexpr std::size_t kMaxNameLength = 4096;
    inline constexpr u32 kMaxTextureExtent = 16384;

    struct MeshVertex {
        Vec3 position;
        Vec3 normal;
        Vec2 uv;
    };
    static_assert(sizeof(MeshVertex) == 32);

    // Triangle list.
    struct MeshData {
        std::vector<MeshVertex> vertices;
        std::vector<u32> indices;
        Aabb bounds;
    };

    struct TextureData {
        u32 width = 0;
        u32 height = 0;
        bool srgb = true;
        std::vector<std::byte> rgba8;  // width * height * 4 bytes, rows top to bottom
    };

    struct SceneNode {
        std::string name;
        i32 parent = -1;  // index of an earlier node, or -1 for a root
        Vec3 translation;
        Quat rotation;
        Vec3 scale{1.0f, 1.0f, 1.0f};
        Guid mesh;     // null: no mesh
        Guid texture;  // null: untextured
        Vec4 base_color{1.0f, 1.0f, 1.0f, 1.0f};
        f32 metallic = 0.0f;
        f32 roughness = 1.0f;

        [[nodiscard]] bool valid_material_factors() const {
            return metallic >= 0 && metallic <= 1 && roughness >= 0 && roughness <= 1;
        }
    };

    struct SceneData {
        std::vector<SceneNode> nodes;  // parents precede their children
    };

    // One JavaScript module, compiled from TypeScript.
    struct ScriptData {
        std::string name;  // for error messages: the source path
        std::string code;
    };

    std::vector<std::byte> serialize(const MeshData& mesh);
    std::vector<std::byte> serialize(const TextureData& texture);
    std::vector<std::byte> serialize(const SceneData& scene);
    // Fields stay text: only the program that loads a world knows its components, some of which come from a game
    // module.
    std::vector<std::byte> serialize(const SceneText& world);
    std::vector<std::byte> serialize(const ScriptData& script);

    // All return InvalidArgument for truncated, mislabelled, oversized-count or inconsistent input.
    Result<MeshData> deserialize_mesh(std::span<const std::byte> bytes);
    Result<TextureData> deserialize_texture(std::span<const std::byte> bytes);
    Result<SceneData> deserialize_scene(std::span<const std::byte> bytes);
    Result<SceneText> deserialize_world(std::span<const std::byte> bytes);
    Result<ScriptData> deserialize_script(std::span<const std::byte> bytes);
}  // namespace ge::assets
