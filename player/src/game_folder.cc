#include "game_folder.hh"

#include <system_error>

namespace ge::player {
    namespace {
        // The Contents folder of the .app, or empty.
        std::filesystem::path bundle_contents(const std::filesystem::path& executable) {
            const auto folder = executable.parent_path();
            const auto contents = folder.parent_path();
            return folder.filename() == "MacOS" && contents.filename() == "Contents" ? contents
                                                                                     : std::filesystem::path{};
        }
    }  // namespace

    std::filesystem::path default_game_folder(const std::filesystem::path& executable) {
        const auto contents = bundle_contents(executable);
        return contents.empty() ? executable.parent_path() : contents / "Resources";
    }

    std::filesystem::path bundled_driver(const std::filesystem::path& executable) {
        const auto contents = bundle_contents(executable);
        const auto driver = contents / "Frameworks" / "libMoltenVK.dylib";
        std::error_code ec;
        return !contents.empty() && std::filesystem::is_regular_file(driver, ec) ? driver : std::filesystem::path{};
    }
}  // namespace ge::player
