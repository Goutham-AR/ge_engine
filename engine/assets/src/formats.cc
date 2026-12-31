#include "gengine/assets/formats.hh"

#include <array>
#include <bit>
#include <cstring>
#include <type_traits>
#include <utility>

namespace ge::assets {
    // Values are written as raw bytes, so any padding would leak indeterminate bytes into cooked files
    // and break deterministic output. These types must stay padding-free.
    static_assert(sizeof(Vec2) == 8 && sizeof(Vec3) == 12 && sizeof(Vec4) == 16 && sizeof(Quat) == 16);
    static_assert(sizeof(Guid) == 16 && sizeof(Aabb) == 24 && sizeof(MeshVertex) == 32);
    static_assert(std::endian::native == std::endian::little, "cooked formats are little-endian");

    namespace {
        using Magic = std::array<char, 4>;
        constexpr Magic kMeshMagic{'G', 'M', 'S', 'H'};
        constexpr Magic kTextureMagic{'G', 'T', 'E', 'X'};
        constexpr Magic kSceneMagic{'G', 'S', 'C', 'N'};
        constexpr Magic kWorldMagic{'G', 'W', 'L', 'D'};
        constexpr Magic kScriptMagic{'G', 'S', 'C', 'R'};

        class Writer {
        public:
            template <typename T>
            void put(const T& value) {
                static_assert(std::is_trivially_copyable_v<T>);
                const auto* p = reinterpret_cast<const std::byte*>(&value);
                bytes_.insert(bytes_.end(), p, p + sizeof(T));
            }
            void put_bytes(std::span<const std::byte> data) { bytes_.insert(bytes_.end(), data.begin(), data.end()); }
            void put_string(std::string_view text) {
                put(static_cast<u32>(text.size()));
                put_bytes(std::as_bytes(std::span{text.data(), text.size()}));
            }
            void put_header(const Magic& magic, u32 version = kFormatVersion) {
                put(magic);
                put(version);
            }
            std::vector<std::byte> take() { return std::move(bytes_); }

        private:
            std::vector<std::byte> bytes_;
        };

        // Every read checks the remaining size; after the first failure all reads fail.
        class Reader {
        public:
            explicit Reader(std::span<const std::byte> bytes) : bytes_(bytes) {}

            template <typename T>
            bool get(T& out) {
                static_assert(std::is_trivially_copyable_v<T>);
                if (remaining() < sizeof(T)) {
                    return fail();
                }
                std::memcpy(&out, bytes_.data() + pos_, sizeof(T));
                pos_ += sizeof(T);
                return true;
            }
            bool get_bytes(std::span<std::byte> out) {
                if (remaining() < out.size()) {
                    return fail();
                }
                std::memcpy(out.data(), bytes_.data() + pos_, out.size());
                pos_ += out.size();
                return true;
            }
            bool get_string(std::string& out) {
                u32 length = 0;
                if (!get(length) || length > kMaxNameLength || remaining() < length) {
                    return fail();
                }
                out.assign(reinterpret_cast<const char*>(bytes_.data() + pos_), length);
                pos_ += length;
                return true;
            }
            // Everything that is left.
            std::string rest() {
                std::string text(remaining(), '\0');
                get_bytes(std::as_writable_bytes(std::span{text}));
                return text;
            }
            bool header(const Magic& expected, u32& version) {
                Magic magic{};
                return (get(magic) && magic == expected && get(version)) || fail();
            }
            bool header(const Magic& expected) {
                u32 version = 0;
                return (header(expected, version) && version == kFormatVersion) || fail();
            }
            // True if count elements of at least min_bytes each could still fit.
            [[nodiscard]] bool can_hold(u64 count, u64 min_bytes) const { return count <= remaining() / min_bytes; }
            [[nodiscard]] std::size_t remaining() const { return ok_ ? bytes_.size() - pos_ : 0; }
            [[nodiscard]] bool finished() const { return ok_ && pos_ == bytes_.size(); }

        private:
            bool fail() {
                ok_ = false;
                return false;
            }

            std::span<const std::byte> bytes_;
            std::size_t pos_ = 0;
            bool ok_ = true;
        };

        template <typename... Args>
        std::unexpected<Error> invalid(std::string_view kind, std::format_string<Args...> fmt, Args&&... args) {
            return make_error(ErrorCode::InvalidArgument, "invalid cooked {}: {}", kind,
                              std::format(fmt, std::forward<Args>(args)...));
        }

        // name length + parent + translation + rotation + scale + 2 guids + colour.
        constexpr u64 kMinNodeBytesV1 = 4 + 4 + 12 + 16 + 12 + 32 + 16;
    }  // namespace

    std::string_view to_string(AssetType type) {
        switch (type) {
            case AssetType::Mesh:
                return "mesh";
            case AssetType::Texture:
                return "texture";
            case AssetType::Scene:
                return "scene";
            case AssetType::World:
                return "world";
            case AssetType::Script:
                return "script";
        }
        return "unknown";
    }

    std::string_view extension(AssetType type) {
        switch (type) {
            case AssetType::Mesh:
                return "gmesh";
            case AssetType::Texture:
                return "gtex";
            case AssetType::Scene:
                return "gscene";
            case AssetType::World:
                return "gworld";
            case AssetType::Script:
                return "gscript";
        }
        return "unknown";
    }

    std::vector<std::byte> serialize(const MeshData& mesh) {
        Writer w;
        w.put_header(kMeshMagic);
        w.put(static_cast<u32>(mesh.vertices.size()));
        w.put(static_cast<u32>(mesh.indices.size()));
        w.put(mesh.bounds);
        for (const MeshVertex& v : mesh.vertices) {
            w.put(v);
        }
        w.put_bytes(std::as_bytes(std::span{mesh.indices}));
        return w.take();
    }

    Result<MeshData> deserialize_mesh(std::span<const std::byte> bytes) {
        Reader r{bytes};
        u32 vertex_count = 0;
        u32 index_count = 0;
        MeshData mesh;
        if (!r.header(kMeshMagic) || !r.get(vertex_count) || !r.get(index_count) || !r.get(mesh.bounds)) {
            return invalid("mesh", "bad or truncated header");
        }
        if (!r.can_hold(u64{vertex_count} * sizeof(MeshVertex) + u64{index_count} * sizeof(u32), 1)) {
            return invalid("mesh", "{} vertices and {} indices exceed the file size", vertex_count, index_count);
        }
        if (index_count % 3 != 0) {
            return invalid("mesh", "index count {} is not a multiple of 3", index_count);
        }
        mesh.vertices.resize(vertex_count);
        mesh.indices.resize(index_count);
        r.get_bytes(std::as_writable_bytes(std::span{mesh.vertices}));
        r.get_bytes(std::as_writable_bytes(std::span{mesh.indices}));
        if (!r.finished()) {
            return invalid("mesh", "size mismatch");
        }
        for (const u32 index : mesh.indices) {
            if (index >= vertex_count) {
                return invalid("mesh", "index {} out of range for {} vertices", index, vertex_count);
            }
        }
        return mesh;
    }

    std::vector<std::byte> serialize(const TextureData& texture) {
        Writer w;
        w.put_header(kTextureMagic);
        w.put(texture.width);
        w.put(texture.height);
        w.put(static_cast<u32>(texture.srgb ? 1 : 0));
        w.put_bytes(texture.rgba8);
        return w.take();
    }

    Result<TextureData> deserialize_texture(std::span<const std::byte> bytes) {
        Reader r{bytes};
        TextureData texture;
        u32 srgb = 0;
        if (!r.header(kTextureMagic) || !r.get(texture.width) || !r.get(texture.height) || !r.get(srgb) || srgb > 1) {
            return invalid("texture", "bad or truncated header");
        }
        // Bound each extent first: with both <= kMaxTextureExtent the byte count cannot overflow.
        if (texture.width == 0 || texture.height == 0 || texture.width > kMaxTextureExtent ||
            texture.height > kMaxTextureExtent) {
            return invalid("texture", "extent {}x{} outside 1..{}", texture.width, texture.height, kMaxTextureExtent);
        }
        const u64 size = u64{texture.width} * texture.height * 4;
        if (size != r.remaining()) {
            return invalid("texture", "{}x{} RGBA8 needs {} bytes, file holds {}", texture.width, texture.height, size,
                           r.remaining());
        }
        texture.srgb = srgb == 1;
        texture.rgba8.resize(size);
        r.get_bytes(texture.rgba8);
        return texture;
    }

    std::vector<std::byte> serialize(const SceneData& scene) {
        Writer w;
        w.put_header(kSceneMagic, kSceneFormatVersion);
        w.put(static_cast<u32>(scene.nodes.size()));
        for (const SceneNode& node : scene.nodes) {
            w.put_string(node.name);
            w.put(node.parent);
            w.put(node.translation);
            w.put(node.rotation);
            w.put(node.scale);
            w.put(node.mesh);
            w.put(node.texture);
            w.put(node.base_color);
            w.put(node.metallic);
            w.put(node.roughness);
        }
        return w.take();
    }

    Result<SceneData> deserialize_scene(std::span<const std::byte> bytes) {
        Reader r{bytes};
        u32 count = 0;
        u32 version = 0;
        if (!r.header(kSceneMagic, version) || !r.get(count)) {
            return invalid("scene", "bad or truncated header");
        }
        if (version != 1 && version != kSceneFormatVersion) {
            return invalid("scene", "unsupported version {}", version);
        }
        const bool has_factors = version >= 2;
        if (!r.can_hold(count, kMinNodeBytesV1 + (has_factors ? 2 * sizeof(f32) : 0))) {
            return invalid("scene", "{} nodes exceed the file size", count);
        }
        SceneData scene;
        scene.nodes.resize(count);
        for (u32 i = 0; i < count; ++i) {
            SceneNode& n = scene.nodes[i];
            if (!r.get_string(n.name) || !r.get(n.parent) || !r.get(n.translation) || !r.get(n.rotation) ||
                !r.get(n.scale) || !r.get(n.mesh) || !r.get(n.texture) || !r.get(n.base_color) ||
                (has_factors && (!r.get(n.metallic) || !r.get(n.roughness)))) {
                return invalid("scene", "node {} is truncated or has a name over {} bytes", i, kMaxNameLength);
            }
            if (!n.valid_material_factors()) {
                return invalid("scene", "node {} material factors must be in [0, 1]", i);
            }
            if (n.parent < -1 || std::cmp_greater_equal(n.parent, i)) {
                return invalid("scene", "node {} has parent {}; parents must precede their children", i, n.parent);
            }
        }
        if (!r.finished()) {
            return invalid("scene", "trailing bytes");
        }
        return scene;
    }

    std::vector<std::byte> serialize(const SceneText& world) {
        const std::string text = write_scene_text(world);
        Writer w;
        w.put_header(kWorldMagic);
        w.put_bytes(std::as_bytes(std::span{text}));
        return w.take();
    }

    Result<SceneText> deserialize_world(std::span<const std::byte> bytes) {
        Reader r{bytes};
        if (!r.header(kWorldMagic)) {
            return invalid("world", "bad or truncated header");
        }
        return parse_scene_text(r.rest());
    }

    std::vector<std::byte> serialize(const ScriptData& script) {
        Writer w;
        w.put_header(kScriptMagic);
        w.put_string(script.name);
        w.put_bytes(std::as_bytes(std::span{script.code}));
        return w.take();
    }

    Result<ScriptData> deserialize_script(std::span<const std::byte> bytes) {
        Reader r{bytes};
        ScriptData script;
        if (!r.header(kScriptMagic) || !r.get_string(script.name)) {
            return invalid("script", "bad or truncated header");
        }
        script.code = r.rest();
        return script;
    }
}  // namespace ge::assets
