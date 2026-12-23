#pragma once

// Builds glTF/PNG fixtures at test time so the repository holds no binary test files.

#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include <stb_image_write.h>

#include "gengine/core/guid.hh"
#include "gengine/core/types.hh"

namespace fixtures {
    class TempDir {
    public:
        TempDir()
            : path_(std::filesystem::temp_directory_path() /
                    ("ge_cooker_test_" + ge::to_string(ge::Guid::generate()))) {
            std::filesystem::create_directories(path_);
        }
        ~TempDir() {
            std::error_code ec;
            std::filesystem::remove_all(path_, ec);
        }
        TempDir(const TempDir&) = delete;
        TempDir& operator=(const TempDir&) = delete;
        TempDir(TempDir&&) = delete;
        TempDir& operator=(TempDir&&) = delete;
        [[nodiscard]] const std::filesystem::path& path() const { return path_; }

    private:
        std::filesystem::path path_;
    };

    inline void write_text(const std::filesystem::path& path, const std::string& text) {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream out{path, std::ios::binary};
        out << text;
    }

    // RGBA8 PNG with pixel (x, y) = (x * 40, y * 80, 200, 255).
    inline void write_png(const std::filesystem::path& path, int width, int height) {
        std::vector<unsigned char> pixels;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                pixels.insert(pixels.end(),
                              {static_cast<unsigned char>(x * 40), static_cast<unsigned char>(y * 80), 200, 255});
            }
        }
        std::filesystem::create_directories(path.parent_path());
        stbi_write_png(path.string().c_str(), width, height, 4, pixels.data(), width * 4);
    }

    inline std::string base64(const std::vector<unsigned char>& bytes) {
        static constexpr char kTable[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string out;
        for (std::size_t i = 0; i < bytes.size(); i += 3) {
            const ge::u32 b0 = bytes[i];
            const ge::u32 b1 = i + 1 < bytes.size() ? bytes[i + 1] : 0U;
            const ge::u32 b2 = i + 2 < bytes.size() ? bytes[i + 2] : 0U;
            const ge::u32 n = (b0 << 16U) | (b1 << 8U) | b2;
            out += kTable[(n >> 18U) & 63U];
            out += kTable[(n >> 12U) & 63U];
            out += i + 1 < bytes.size() ? kTable[(n >> 6U) & 63U] : '=';
            out += i + 2 < bytes.size() ? kTable[n & 63U] : '=';
        }
        return out;
    }

    // One triangle: positions (0,0,0) (1,0,0) (0,1,0), normals +Z, uvs, u16 indices 0 1 2.
    // Byte layout: positions @0 (36), normals @36 (36), uvs @72 (24), indices @96 (6) -> 104 bytes padded.
    inline std::string triangle_buffer_uri() {
        std::vector<unsigned char> bytes;
        auto put_f32 = [&](float v) {
            unsigned char b[4];
            std::memcpy(b, &v, 4);
            bytes.insert(bytes.end(), b, b + 4);
        };
        for (const float v : {0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f}) {
            put_f32(v);
        }
        for (int i = 0; i < 3; ++i) {
            put_f32(0);
            put_f32(0);
            put_f32(1);
        }
        for (const float v : {0.f, 0.f, 1.f, 0.f, 0.f, 1.f}) {
            put_f32(v);
        }
        bytes.insert(bytes.end(), {0, 0, 1, 0, 2, 0, 0, 0});
        return "data:application/octet-stream;base64," + base64(bytes);
    }

    struct GltfOptions {
        int mode = 4;  // triangles
        bool with_normals = true;
        std::string image_uri;  // empty: untextured
        int primitives = 1;
        std::string nodes = R"([{"name":"root","children":[1]},{"name":"child","mesh":0,"translation":[0,2,0]}])";
    };

    inline std::string gltf(const GltfOptions& o) {
        std::string attributes = R"("POSITION":0)";
        if (o.with_normals) {
            attributes += R"(,"NORMAL":1)";
        }
        attributes += R"(,"TEXCOORD_0":2)";
        std::string material;
        std::string textures;
        if (!o.image_uri.empty()) {
            material = R"(,"material":0)";
            textures = std::format(
                R"(,"materials":[{{"pbrMetallicRoughness":{{"baseColorTexture":{{"index":0}},"baseColorFactor":[1,0.5,0.25,1]}}}}],"textures":[{{"source":0}}],"images":[{{"uri":"{}"}}])",
                o.image_uri);
        }
        std::string primitives;
        for (int i = 0; i < o.primitives; ++i) {
            primitives += std::format(R"({}{{"attributes":{{{}}},"indices":3,"mode":{}{}}})", i == 0 ? "" : ",",
                                      attributes, o.mode, material);
        }
        return std::format(
            R"({{"asset":{{"version":"2.0"}},"scene":0,"scenes":[{{"nodes":[0]}}],"nodes":{},"meshes":[{{"name":"tri","primitives":[{}]}}],)"
            R"("buffers":[{{"byteLength":104,"uri":"{}"}}],)"
            R"("bufferViews":[{{"buffer":0,"byteOffset":0,"byteLength":36}},{{"buffer":0,"byteOffset":36,"byteLength":36}},{{"buffer":0,"byteOffset":72,"byteLength":24}},{{"buffer":0,"byteOffset":96,"byteLength":6}}],)"
            R"("accessors":[{{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]}},{{"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"}},{{"bufferView":2,"componentType":5126,"count":3,"type":"VEC2"}},{{"bufferView":3,"componentType":5123,"count":3,"type":"SCALAR"}}]{}}})",
            o.nodes, primitives, triangle_buffer_uri(), textures);
    }
}  // namespace fixtures
