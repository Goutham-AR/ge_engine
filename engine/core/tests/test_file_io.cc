#include <doctest/doctest.h>

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <system_error>

#include "gengine/core/file_io.hh"
#include "gengine/core/guid.hh"

using namespace ge;
namespace fs = std::filesystem;

namespace {
    struct Folder {
        fs::path path = fs::temp_directory_path() / ("ge_file_io_" + to_string(Guid::generate()));
        Folder() { fs::create_directories(path); }
        ~Folder() {
            std::error_code ec;
            fs::permissions(path, fs::perms::owner_all, ec);
            fs::remove_all(path, ec);
        }
        Folder(const Folder&) = delete;
        Folder& operator=(const Folder&) = delete;
        Folder(Folder&&) = delete;
        Folder& operator=(Folder&&) = delete;
    };

    std::span<const std::byte> bytes(std::string_view text) { return std::as_bytes(std::span{text}); }
}  // namespace

TEST_CASE("a written file reads back and replaces the old one") {
    const Folder folder;
    const fs::path file = folder.path / "a.txt";
    REQUIRE(write_file(file, bytes("a longer first version")).has_value());
    REQUIRE(write_file(file, bytes("second")).has_value());
    CHECK(read_text(file).value() == "second");
    CHECK_FALSE(fs::exists(folder.path / "a.txt.tmp"));
}

TEST_CASE("a failed write keeps the old content and leaves nothing behind") {
    const Folder folder;
    const fs::path file = folder.path / "a.txt";
    REQUIRE(write_file(file, bytes("old")).has_value());
    fs::permissions(folder.path, fs::perms::owner_read | fs::perms::owner_exec);
    const auto written = write_file(file, bytes("new"));
    fs::permissions(folder.path, fs::perms::owner_all);
    REQUIRE_FALSE(written.has_value());
    CHECK(written.error().code == ErrorCode::IoError);
    CHECK(read_text(file).value() == "old");
    CHECK_FALSE(fs::exists(folder.path / "a.txt.tmp"));
}

TEST_CASE("a missing file and a folder are reported differently") {
    const Folder folder;
    CHECK(read_file(folder.path / "none").error().code == ErrorCode::NotFound);
    CHECK(read_file(folder.path).error().code == ErrorCode::IoError);
}
