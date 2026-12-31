#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "cook.hh"
#include "fixtures.hh"
#include "gengine/assets/formats.hh"
#include "gengine/assets/loader.hh"
#include "gengine/assets/meta.hh"
#include "gengine/core/math/common.hh"
#include "gengine/core/math/transform.hh"

using namespace ge;
using namespace ge::assets;
namespace fs = std::filesystem;

namespace {
    std::map<std::string, std::string> read_tree(const fs::path& dir) {
        std::map<std::string, std::string> files;
        for (const auto& entry : fs::recursive_directory_iterator(dir)) {
            if (entry.is_regular_file()) {
                std::ifstream in{entry.path(), std::ios::binary};
                files[fs::relative(entry.path(), dir).generic_string()] =
                    std::string{std::istreambuf_iterator<char>(in), {}};
            }
        }
        return files;
    }

    bool any_file_for(const fs::path& dir, const Guid& guid) {
        const std::string prefix = to_string(guid);
        return std::ranges::any_of(fs::directory_iterator(dir),
                                   [&](const auto& e) { return e.path().filename().string().starts_with(prefix); });
    }

    std::string with_required_extension(std::string gltf, std::string_view extension) {
        const std::string marker = R"({"asset":{"version":"2.0"},)";
        const std::string fields = std::format(R"("extensionsUsed":["{0}"],"extensionsRequired":["{0}"],)", extension);
        gltf.insert(marker.size(), fields);
        return gltf;
    }

    std::string replaced(std::string text, std::string_view from, std::string_view to) {
        const auto at = text.find(from);
        REQUIRE(at != std::string::npos);
        return text.replace(at, from.size(), to);
    }

    const SceneNode* node_named(const SceneData& scene, std::string_view name) {
        const auto it = std::ranges::find(scene.nodes, name, &SceneNode::name);
        return it == scene.nodes.end() ? nullptr : &*it;
    }
}  // namespace

TEST_CASE("png cooks to an sRGB RGBA8 texture") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_png(src.path() / "tex.png", 4, 2);
    const auto report = cooker::cook_directory(src.path(), out.path());
    CHECK(report.errors.empty());
    auto loader = AssetLoader::open(out.path());
    REQUIRE(loader.has_value());
    const auto guid = loader->find("tex.png", AssetType::Texture);
    REQUIRE(guid.has_value());
    CHECK(*guid == read_meta(src.path() / "tex.png").value());
    const auto tex = loader->load_texture(*guid);
    REQUIRE(tex.has_value());
    CHECK(tex->width == 4);
    CHECK(tex->height == 2);
    CHECK(tex->srgb);
    // pixel (3, 1) = (120, 80, 200, 255)
    const std::size_t at = ((std::size_t{1} * 4) + 3) * 4;
    CHECK(tex->rgba8[at] == std::byte{120});
    CHECK(tex->rgba8[at + 1] == std::byte{80});
    CHECK(tex->rgba8[at + 2] == std::byte{200});
    CHECK(tex->rgba8[at + 3] == std::byte{255});
}

TEST_CASE("gltf with a two-node hierarchy and a textured triangle cooks to mesh, texture and scene") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_png(src.path() / "tex.png", 2, 2);
    fixtures::write_text(src.path() / "scene.gltf", fixtures::gltf({.image_uri = "tex.png"}));
    const auto report = cooker::cook_directory(src.path(), out.path());
    REQUIRE(report.errors.empty());

    auto loader = AssetLoader::open(out.path());
    REQUIRE(loader.has_value());
    const auto scene_guid = loader->find("scene.gltf", AssetType::Scene);
    REQUIRE(scene_guid.has_value());
    CHECK(*scene_guid == read_meta(src.path() / "scene.gltf").value());
    const auto scene = loader->load_scene(*scene_guid);
    REQUIRE(scene.has_value());
    REQUIRE(scene->nodes.size() == 2);
    CHECK(scene->nodes[0].name == "root");
    CHECK(scene->nodes[0].parent == -1);
    CHECK_FALSE(scene->nodes[0].mesh.valid());
    CHECK(scene->nodes[1].name == "child");
    CHECK(scene->nodes[1].parent == 0);
    CHECK(scene->nodes[1].translation == Vec3{0, 2, 0});
    CHECK(scene->nodes[1].texture == read_meta(src.path() / "tex.png").value());
    CHECK(scene->nodes[1].base_color == Vec4{1, 0.5f, 0.25f, 1});
    CHECK(scene->nodes[1].metallic == 1.0f);
    CHECK(scene->nodes[1].roughness == 1.0f);

    const auto mesh_guid = loader->find("scene.gltf#mesh0", AssetType::Mesh);
    REQUIRE(mesh_guid.has_value());
    CHECK(scene->nodes[1].mesh == *mesh_guid);
    const auto mesh = loader->load_mesh(*mesh_guid);
    REQUIRE(mesh.has_value());
    REQUIRE(mesh->vertices.size() == 3);
    CHECK(mesh->vertices[1].position == Vec3{1, 0, 0});
    CHECK(mesh->vertices[2].normal == Vec3{0, 0, 1});
    CHECK(mesh->vertices[2].uv == Vec2{0, 1});
    CHECK(mesh->indices == std::vector<u32>{0, 1, 2});
    CHECK(mesh->bounds.max == Vec3{1, 1, 0});
    CHECK(loader->find("tex.png", AssetType::Texture).has_value());
    CHECK(loader->entries().size() == 3);
}

TEST_CASE("glTF material factors survive cooking and invalid factors fail at import") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_png(src.path() / "tex.png", 2, 2);
    const auto gltf = replaced(fixtures::gltf({.image_uri = "tex.png"}), R"("baseColorFactor")",
                               R"("metallicFactor":0.25,"roughnessFactor":0.75,"baseColorFactor")");
    fixtures::write_text(src.path() / "material.gltf", gltf);
    REQUIRE(cooker::cook_directory(src.path(), out.path()).errors.empty());
    auto loader = AssetLoader::open(out.path());
    REQUIRE(loader.has_value());
    const auto scene = loader->load_scene(loader->find("material.gltf", AssetType::Scene).value());
    REQUIRE(scene.has_value());
    REQUIRE(scene->nodes.size() == 2);
    CHECK(scene->nodes[1].metallic == 0.25f);
    CHECK(scene->nodes[1].roughness == 0.75f);
    fixtures::write_text(src.path() / "material.gltf", replaced(gltf, "0.75", "1.5"));
    CHECK_FALSE(cooker::cook_directory(src.path(), out.path()).errors.empty());
}

TEST_CASE("multi-primitive mesh becomes one child node per primitive") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_text(src.path() / "multi.gltf",
                         fixtures::gltf({.primitives = 2, .nodes = R"([{"name":"body","mesh":0}])"}));
    const auto report = cooker::cook_directory(src.path(), out.path());
    REQUIRE(report.errors.empty());
    auto loader = AssetLoader::open(out.path());
    const auto scene = loader->load_scene(loader->find("multi.gltf", AssetType::Scene).value());
    REQUIRE(scene.has_value());
    REQUIRE(scene->nodes.size() == 3);
    CHECK_FALSE(scene->nodes[0].mesh.valid());
    const SceneNode* first = node_named(*scene, "body#0");
    const SceneNode* second = node_named(*scene, "body#1");
    REQUIRE(first != nullptr);
    REQUIRE(second != nullptr);
    CHECK(first->parent == 0);
    CHECK(second->parent == 0);
    CHECK(first->mesh == loader->find("multi.gltf#mesh0", AssetType::Mesh).value());
    CHECK(second->mesh == loader->find("multi.gltf#mesh1", AssetType::Mesh).value());
    CHECK(first->mesh != second->mesh);
    CHECK(first->metallic == 1.0f);
    CHECK(second->roughness == 1.0f);
}

TEST_CASE("node matrix is decomposed into TRS") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    // Column-major T(1,2,3) * S(2,2,2).
    fixtures::write_text(
        src.path() / "m.gltf",
        fixtures::gltf({.nodes = R"([{"name":"m","mesh":0,"matrix":[2,0,0,0, 0,2,0,0, 0,0,2,0, 1,2,3,1]}])"}));
    const auto report = cooker::cook_directory(src.path(), out.path());
    REQUIRE(report.errors.empty());
    auto loader = AssetLoader::open(out.path());
    const auto scene = loader->load_scene(loader->find("m.gltf", AssetType::Scene).value());
    REQUIRE(scene.has_value());
    REQUIRE(scene->nodes.size() == 1);
    CHECK(approx_equal(scene->nodes[0].translation, Vec3{1, 2, 3}));
    CHECK(approx_equal(scene->nodes[0].scale, Vec3{2, 2, 2}));
    CHECK(approx_equal(scene->nodes[0].rotation, Quat::identity()));
}

TEST_CASE("a mirrored node matrix keeps its mirror") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    // Column-major T(5,0,0) * Rz(90 degrees) * S(-1,1,1).
    fixtures::write_text(
        src.path() / "m.gltf",
        fixtures::gltf({.nodes = R"([{"name":"m","mesh":0,"matrix":[0,-1,0,0, -1,0,0,0, 0,0,1,0, 5,0,0,1]}])"}));
    const auto report = cooker::cook_directory(src.path(), out.path());
    REQUIRE(report.errors.empty());
    auto loader = AssetLoader::open(out.path());
    const auto scene = loader->load_scene(loader->find("m.gltf", AssetType::Scene).value());
    REQUIRE(scene.has_value());
    REQUIRE(scene->nodes.size() == 1);
    const SceneNode& node = scene->nodes[0];
    const Mat4 expected{{Vec4{0, -1, 0, 0}, Vec4{-1, 0, 0, 0}, Vec4{0, 0, 1, 0}, Vec4{5, 0, 0, 1}}};
    CHECK(approx_equal(compose(Trs{.translation = node.translation, .rotation = node.rotation, .scale = node.scale}),
                       expected));
}

TEST_CASE("unsupported glTF content fails that asset only") {
    struct Case {
        const char* name;
        std::string text;
        const char* reason;
    };
    const std::string index_accessor = R"({"bufferView":3,"componentType":5123,"count":3,"type":"SCALAR")";
    const std::string normal_accessor = R"({"bufferView":1,"componentType":5126,)";
    const std::string long_name(kMaxNameLength + 1, 'n');
    const std::string long_part(kMaxNameLength - 1, 'n');  // fits, but not with the "#0" of a primitive's node
    const std::vector<Case> cases{
        {"sparse indices",
         replaced(
             fixtures::gltf({}), index_accessor,
             index_accessor +
                 R"(,"sparse":{"count":1,"indices":{"bufferView":3,"componentType":5123},"values":{"bufferView":3}})"),
         "sparse"},
        {"accessor without data", replaced(fixtures::gltf({}), normal_accessor, R"({"componentType":5126,)"),
         "no buffer view"},
        {"node name too long", fixtures::gltf({.nodes = std::format(R"([{{"name":"{}","mesh":0}}])", long_name)}),
         "name"},
        {"part name too long",
         fixtures::gltf({.primitives = 2, .nodes = std::format(R"([{{"name":"{}","mesh":0}}])", long_part)}), "name"},
        {"points mode", fixtures::gltf({.mode = 0}), "triangle"},
        {"missing NORMAL", fixtures::gltf({.with_normals = false}), "NORMAL"},
        {"jpeg image", fixtures::gltf({.image_uri = "tex.jpg"}), "PNG"},
        {"malformed json", R"({"asset":{"version":"2.0"},"nodes":[)", "parse"},
        {"required extension", with_required_extension(fixtures::gltf({}), "KHR_draco_mesh_compression"),
         "KHR_draco_mesh_compression"},
        {"no scenes", R"({"asset":{"version":"2.0"}})", "scene"},
    };
    for (const Case& c : cases) {
        SUBCASE(c.name) {
            const fixtures::TempDir src;
            const fixtures::TempDir out;
            fixtures::write_png(src.path() / "good.png", 2, 2);
            fixtures::write_text(src.path() / "tex.jpg", "not really a jpeg");
            fixtures::write_text(src.path() / "bad.gltf", c.text);
            const auto report = cooker::cook_directory(src.path(), out.path());
            REQUIRE(report.errors.size() == 1);
            CHECK(report.errors[0].find("bad.gltf") != std::string::npos);
            CHECK(report.errors[0].find(c.reason) != std::string::npos);

            const Guid bad = read_meta(src.path() / "bad.gltf").value();
            CHECK_FALSE(any_file_for(out.path(), bad));
            CHECK_FALSE(any_file_for(out.path(), derive_guid(bad, "mesh", 0)));
            auto loader = AssetLoader::open(out.path());
            REQUIRE(loader.has_value());
            CHECK(loader->find("good.png", AssetType::Texture).has_value());
            CHECK_FALSE(loader->find("bad.gltf", AssetType::Scene).has_value());
        }
    }
}

TEST_CASE("cooking twice is byte-identical and keeps meta files") {
    const fixtures::TempDir src;
    const fixtures::TempDir out_a;
    const fixtures::TempDir out_b;
    fixtures::write_png(src.path() / "tex.png", 3, 3);
    fixtures::write_text(src.path() / "sub/scene.gltf", fixtures::gltf({.image_uri = "../tex.png"}));
    REQUIRE(cooker::cook_directory(src.path(), out_a.path()).errors.empty());
    const auto metas = read_tree(src.path());
    const auto meta_time = fs::last_write_time(src.path() / "tex.png.meta");

    REQUIRE(cooker::cook_directory(src.path(), out_b.path()).errors.empty());
    CHECK(read_tree(out_a.path()) == read_tree(out_b.path()));
    CHECK(read_tree(src.path()) == metas);
    CHECK(fs::last_write_time(src.path() / "tex.png.meta") == meta_time);
    CHECK(read_tree(out_a.path()).size() == 4);  // texture, mesh, scene, manifest
}

TEST_CASE("an image outside the source directory is an error") {
    const fixtures::TempDir outside;
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_png(outside.path() / "tex.png", 2, 2);
    const std::string uri = fs::relative(outside.path() / "tex.png", src.path()).generic_string();
    fixtures::write_text(src.path() / "scene.gltf", fixtures::gltf({.image_uri = uri}));
    const auto report = cooker::cook_directory(src.path(), out.path());
    REQUIRE(report.errors.size() == 1);
    CHECK(report.errors[0].find("outside") != std::string::npos);
    CHECK_FALSE(fs::exists(outside.path() / "tex.png.meta"));
}

TEST_CASE("a copied .meta makes the second asset fail") {
    const fixtures::TempDir src;
    const fixtures::TempDir out;
    fixtures::write_png(src.path() / "a.png", 2, 2);
    fixtures::write_png(src.path() / "b.png", 2, 2);
    REQUIRE(ensure_meta(src.path() / "a.png").has_value());
    fs::copy_file(src.path() / "a.png.meta", src.path() / "b.png.meta");
    const auto report = cooker::cook_directory(src.path(), out.path());
    REQUIRE(report.errors.size() == 1);
    CHECK(report.errors[0].starts_with("b.png:"));
    CHECK(report.errors[0].find("already used by a.png") != std::string::npos);
    CHECK(AssetLoader::open(out.path()).value().find("a.png", AssetType::Texture).has_value());
}
