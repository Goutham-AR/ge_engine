#include "save_path.hh"

#include <algorithm>
#include <string>
#include <system_error>

namespace ge::editor {
    namespace {
        // Ignores case: file names usually do on macOS.
        bool has_scene_extension(const std::filesystem::path& path) {
            std::string extension = path.extension().string();
            std::ranges::transform(extension, extension.begin(),
                                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
            return extension == ".scene";
        }
    }  // namespace

    Result<std::optional<std::filesystem::path>> choose_save_path(const std::optional<std::filesystem::path>& current,
                                                                  bool ask, const SaveDialog& dialog) {
        if (current && !ask) {
            return current;
        }
        std::optional<std::filesystem::path> chosen = dialog();
        if (!chosen || has_scene_extension(*chosen)) {
            return chosen;
        }
        *chosen += ".scene";
        std::error_code ignored;
        if (std::filesystem::exists(*chosen, ignored)) {
            return make_error(ErrorCode::InvalidArgument,
                              "not saved: {} already exists; choose it by its full name to replace it",
                              chosen->filename().string());
        }
        return chosen;
    }
}  // namespace ge::editor
