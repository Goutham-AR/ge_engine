#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <system_error>

#include "gengine/assets/formats.hh"
#include "gengine/assets/loader.hh"
#include "gengine/assets/manifest.hh"
#include "gengine/renderer/renderer.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"
#include "gengine/runtime/render_assets.hh"
#include "gengine/scene/components.hh"
#include "gengine/scene/world.hh"

// GPU tests (label "gpu").
using namespace ge;
namespace fs = std::filesystem;

namespace {
    const Guid kMesh{0x11, 1};
    const Guid kTexture{0x22, 2};

    void write(const fs::path& path, const std::string& bytes) {
        std::ofstream out{path, std::ios::binary};
        out << bytes;
    }
    void write(const fs::path& path, const std::vector<std::byte>& bytes) {
        write(path, std::string{reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    }

    struct Fixture {
        fs::path dir = fs::temp_directory_path() / ("ge_render_assets_" + to_string(Guid::generate()));
        std::unique_ptr<rhi::Device> device;
        std::unique_ptr<renderer::Renderer> renderer;
        std::unique_ptr<assets::AssetLoader> loader;

        Fixture() {
            fs::create_directories(dir);
            assets::MeshData mesh;
            mesh.vertices.resize(3);
            mesh.indices = {0, 1, 2};
            write(dir / (to_string(kMesh) + ".gmesh"), assets::serialize(mesh));
            assets::TextureData tex{.width = 1, .height = 1, .srgb = true, .rgba8 = std::vector<std::byte>(4)};
            write(dir / (to_string(kTexture) + ".gtex"), assets::serialize(tex));
            write(dir / "manifest.txt", assets::write_manifest({
                                            {.guid = kMesh, .type = assets::AssetType::Mesh, .source = "m.gltf#mesh0"},
                                            {.guid = kTexture, .type = assets::AssetType::Texture, .source = "t.png"},
                                        }));
            auto opened = assets::AssetLoader::open(dir);
            REQUIRE(opened.has_value());
            loader = std::make_unique<assets::AssetLoader>(std::move(*opened));

            auto created = rhi::vulkan::create_device({.enable_validation = true});
            REQUIRE_MESSAGE(created.has_value(), (created ? "" : created.error().message));
            device = std::move(*created);
            auto r = renderer::Renderer::create(*device, GE_TEST_SHADER_DIR, rhi::Format::RGBA8Unorm);
            REQUIRE_MESSAGE(r.has_value(), (r ? "" : r.error().message));
            renderer = std::move(*r);
        }
        ~Fixture() {
            renderer.reset();
            device->wait_idle();
            CHECK(device->validation_error_count() == 0);
            std::error_code ec;
            fs::remove_all(dir, ec);
        }
        Fixture(const Fixture&) = delete;
        Fixture& operator=(const Fixture&) = delete;
        Fixture(Fixture&&) = delete;
        Fixture& operator=(Fixture&&) = delete;
    };
}  // namespace

TEST_CASE("sync uploads each referenced asset once") {
    Fixture f;
    scene::World world;
    const scene::Entity a = world.create();
    world.add<scene::MeshRenderer>(a, kMesh, kTexture);
    const scene::Entity b = world.create();
    world.add<scene::MeshRenderer>(b, kMesh);  // same mesh, untextured

    const auto first = runtime::sync_render_assets(world, *f.loader, *f.renderer);
    REQUIRE(first.has_value());
    CHECK(*first == 2);
    CHECK(f.renderer->has_mesh(kMesh));
    CHECK(f.renderer->has_texture(kTexture));
    const auto second = runtime::sync_render_assets(world, *f.loader, *f.renderer);
    REQUIRE(second.has_value());
    CHECK(*second == 0);
}

TEST_CASE("sync reports a missing cooked asset as NotFound naming the guid") {
    Fixture f;
    scene::World world;
    const Guid missing{0xdead, 0xbeef};
    world.add<scene::MeshRenderer>(world.create(), missing);
    const auto result = runtime::sync_render_assets(world, *f.loader, *f.renderer);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ErrorCode::NotFound);
    CHECK(result.error().message.find(to_string(missing)) != std::string::npos);
}

TEST_CASE("one missing asset does not stop the others and is reported once") {
    Fixture f;
    scene::World world;
    const Guid missing{0xdead, 0xbeef};
    world.add<scene::MeshRenderer>(world.create(), missing);
    world.add<scene::MeshRenderer>(world.create(), missing);
    world.add<scene::MeshRenderer>(world.create(), kMesh, kTexture);

    runtime::RenderAssetSync sync;
    const auto first = sync.update(world, *f.loader, *f.renderer);
    CHECK(first.uploaded == 2);
    REQUIRE(first.failures.size() == 1);
    CHECK(first.failures[0].guid == missing);
    CHECK(first.failures[0].error.code == ErrorCode::NotFound);
    CHECK(f.renderer->has_mesh(kMesh));
    CHECK(f.renderer->has_texture(kTexture));

    const auto second = sync.update(world, *f.loader, *f.renderer);
    CHECK(second.uploaded == 0);
    CHECK(second.failures.empty());

    sync.reset();
    CHECK(sync.update(world, *f.loader, *f.renderer).failures.size() == 1);
}

TEST_CASE("a texture used as a mesh by mistake still loads as a texture") {
    Fixture f;
    scene::World world;
    world.add<scene::MeshRenderer>(world.create(), kTexture, kTexture);
    runtime::RenderAssetSync sync;
    const auto report = sync.update(world, *f.loader, *f.renderer);
    CHECK(report.failures.size() == 1);
    CHECK(report.uploaded == 1);
    CHECK(f.renderer->has_texture(kTexture));
}
