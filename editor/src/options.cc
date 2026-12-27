#include "options.hh"

#include <string_view>
#include <utility>

namespace ge::editor {
    Result<EditorOptions> parse_options(std::span<const char* const> args,
                                        const std::filesystem::path& default_assets) {
        EditorOptions options{.assets_dir = default_assets};
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string_view arg = args[i];
            if (arg == "--help") {
                options.help = true;
            } else if (arg == "--assets") {
                if (i + 1 == args.size() || std::string_view(args[i + 1]).empty()) {
                    return make_error(ErrorCode::InvalidArgument, "--assets needs a folder");
                }
                options.assets_dir = args[++i];
            } else if (arg.starts_with('-')) {
                return make_error(ErrorCode::InvalidArgument, "unknown option {}", arg);
            } else if (options.scene) {
                return make_error(ErrorCode::InvalidArgument, "only one scene can be opened, but {} was given too",
                                  arg);
            } else {
                options.scene = arg;
            }
        }
        return options;
    }

    std::filesystem::path with_scene_extension(std::filesystem::path path) {
        if (path.extension() != ".scene") {
            path += ".scene";
        }
        return path;
    }
}  // namespace ge::editor
