#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

#include "gengine/assets/manifest.hh"
#include "gengine/assets/meta.hh"
#include "temp_dir.hh"

using namespace ge;
using namespace ge::assets;

namespace {
    void write_text(const std::filesystem::path& path, const std::string& text) {
        std::ofstream out{path, std::ios::binary};
        out << text;
    }
}  // namespace

TEST_CASE("ensure_meta writes once and then reads the same guid") {
    const TempDir dir;
    const auto source = dir.path() / "rock.png";
    write_text(source, "png");
    CHECK(read_meta(source).error().code == ErrorCode::NotFound);

    const auto first = ensure_meta(source);
    REQUIRE(first.has_value());
    CHECK(first->valid());
    CHECK(std::filesystem::exists(dir.path() / "rock.png.meta"));
    const auto written_at = std::filesystem::last_write_time(dir.path() / "rock.png.meta");

    const auto second = ensure_meta(source);
    REQUIRE(second.has_value());
    CHECK(*second == *first);
    CHECK(read_meta(source).value() == *first);
    CHECK(std::filesystem::last_write_time(dir.path() / "rock.png.meta") == written_at);
}

TEST_CASE("malformed meta is InvalidArgument and is never overwritten") {
    const TempDir dir;
    const auto source = dir.path() / "rock.png";
    write_text(dir.path() / "rock.png.meta", "guid = not-a-guid\n");
    CHECK(read_meta(source).error().code == ErrorCode::InvalidArgument);
    CHECK(ensure_meta(source).error().code == ErrorCode::InvalidArgument);
    std::ifstream in{dir.path() / "rock.png.meta"};
    std::string line;
    std::getline(in, line);
    CHECK(line == "guid = not-a-guid");
}

TEST_CASE("meta tolerates surrounding whitespace") {
    const TempDir dir;
    const auto source = dir.path() / "a.gltf";
    write_text(dir.path() / "a.gltf.meta", "  guid = 0123456789abcdeffedcba9876543210  \r\n");
    CHECK(read_meta(source).value() == Guid{0x0123456789abcdef, 0xfedcba9876543210});
}

TEST_CASE("manifest is sorted and round-trips") {
    std::vector<ManifestEntry> entries{
        {.guid = Guid{2, 0}, .type = AssetType::Mesh, .source = "truck.gltf#mesh0"},
        {.guid = Guid{1, 0}, .type = AssetType::Texture, .source = "dir with space/tex.png"},
        {.guid = Guid{3, 0}, .type = AssetType::Scene, .source = "truck.gltf"},
        {.guid = Guid{4, 0}, .type = AssetType::World, .source = "main.scene"},
        {.guid = Guid{5, 0}, .type = AssetType::Script, .source = "spin.ts"},
    };
    const std::string text = write_manifest(entries);
    CHECK(text.starts_with(to_string(Guid{1, 0}) + " texture dir with space/tex.png\n"));
    const auto parsed = parse_manifest(text);
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->size() == 5);
    CHECK((*parsed)[0].guid == Guid{1, 0});
    CHECK((*parsed)[0].source == "dir with space/tex.png");
    CHECK((*parsed)[1].type == AssetType::Mesh);
    CHECK((*parsed)[2].type == AssetType::Scene);
    CHECK((*parsed)[3].type == AssetType::World);
    CHECK((*parsed)[4].type == AssetType::Script);
    CHECK(write_manifest(*parsed) == text);
}

TEST_CASE("malformed manifest lines are rejected with the line number") {
    const auto bad_type = parse_manifest(to_string(Guid{1, 0}) + " sound a.wav\n");
    REQUIRE_FALSE(bad_type.has_value());
    CHECK(bad_type.error().code == ErrorCode::InvalidArgument);
    CHECK(bad_type.error().message.find("line 1") != std::string::npos);
    CHECK_FALSE(parse_manifest("xyz mesh a\n").has_value());
    CHECK_FALSE(parse_manifest(to_string(Guid{1, 0}) + " mesh\n").has_value());
    CHECK(parse_manifest("").value().empty());
}

TEST_CASE("manifest with a duplicate guid is rejected") {
    const std::string line = to_string(Guid{1, 0}) + " mesh a.gltf#mesh0\n";
    const auto parsed = parse_manifest(line + line);
    REQUIRE_FALSE(parsed.has_value());
    CHECK(parsed.error().code == ErrorCode::InvalidArgument);
}
