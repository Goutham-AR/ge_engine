#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "gengine/assets/formats.hh"
#include "gengine/assets/loader.hh"
#include "gengine/assets/manifest.hh"
#include "temp_dir.hh"

using namespace ge;
using namespace ge::assets;

namespace {
    void write_bytes(const std::filesystem::path& path, const std::vector<std::byte>& bytes) {
        std::ofstream out{path, std::ios::binary};
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }

    void write_text(const std::filesystem::path& path, const std::string& text) {
        std::ofstream out{path, std::ios::binary};
        out << text;
    }

    const Guid kMesh{0xaaaa, 1};
    const Guid kTex{0xbbbb, 2};
    const Guid kScene{0xcccc, 3};

    void cook_fixture(const std::filesystem::path& dir) {
        MeshData mesh;
        mesh.vertices.resize(3);
        mesh.indices = {0, 1, 2};
        write_bytes(dir / (to_string(kMesh) + ".gmesh"), serialize(mesh));
        TextureData tex{.width = 1, .height = 1, .srgb = false, .rgba8 = std::vector<std::byte>(4, std::byte{7})};
        write_bytes(dir / (to_string(kTex) + ".gtex"), serialize(tex));
        SceneData scene;
        scene.nodes.push_back(SceneNode{.name = "only", .mesh = kMesh});
        write_bytes(dir / (to_string(kScene) + ".gscene"), serialize(scene));
        write_text(dir / "manifest.txt", write_manifest({
                                             {.guid = kMesh, .type = AssetType::Mesh, .source = "a.gltf#mesh0"},
                                             {.guid = kTex, .type = AssetType::Texture, .source = "t.png"},
                                             {.guid = kScene, .type = AssetType::Scene, .source = "a.gltf"},
                                         }));
    }
}  // namespace

TEST_CASE("loader finds assets by source path and loads them") {
    const TempDir dir;
    cook_fixture(dir.path());
    auto loader = AssetLoader::open(dir.path());
    REQUIRE(loader.has_value());
    CHECK(loader->find("a.gltf", AssetType::Scene).value() == kScene);
    CHECK(loader->find("a.gltf", AssetType::Mesh).error().code == ErrorCode::NotFound);
    CHECK(loader->find("missing.gltf", AssetType::Scene).error().code == ErrorCode::NotFound);

    const auto scene = loader->load_scene(kScene);
    REQUIRE(scene.has_value());
    CHECK(scene->nodes.at(0).mesh == kMesh);
    CHECK(loader->load_mesh(kMesh).value().indices.size() == 3);
    CHECK(loader->load_texture(kTex).value().rgba8.size() == 4);
}

TEST_CASE("missing cooked file is NotFound naming the guid") {
    const TempDir dir;
    cook_fixture(dir.path());
    std::filesystem::remove(dir.path() / (to_string(kMesh) + ".gmesh"));
    auto loader = AssetLoader::open(dir.path());
    REQUIRE(loader.has_value());
    const auto mesh = loader->load_mesh(kMesh);
    REQUIRE_FALSE(mesh.has_value());
    CHECK(mesh.error().code == ErrorCode::NotFound);
    CHECK(mesh.error().message.find(to_string(kMesh)) != std::string::npos);
}

TEST_CASE("a corrupt cooked file is InvalidArgument naming the file") {
    const TempDir dir;
    cook_fixture(dir.path());
    write_text(dir.path() / (to_string(kTex) + ".gtex"), "junk");
    auto loader = AssetLoader::open(dir.path());
    REQUIRE(loader.has_value());
    const auto tex = loader->load_texture(kTex);
    REQUIRE_FALSE(tex.has_value());
    CHECK(tex.error().code == ErrorCode::InvalidArgument);
    CHECK(tex.error().message.find(to_string(kTex)) != std::string::npos);
}

TEST_CASE("opening a directory without a manifest is NotFound") {
    const TempDir dir;
    CHECK(AssetLoader::open(dir.path()).error().code == ErrorCode::NotFound);
}
