#include "options.hh"

#include <charconv>
#include <memory>
#include <string_view>
#include <system_error>

namespace ge::player {
    Result<PlayerOptions> parse_options(std::span<const char* const> args) {
        PlayerOptions options;
        for (std::size_t i = 0; i < args.size(); ++i) {
            const std::string_view arg = args[i];
            if (arg == "--help") {
                options.help = true;
            } else if (arg == "--validate") {
                options.validate = true;
            } else if (arg == "--frames") {
                const std::string_view count = i + 1 < args.size() ? args[++i] : "";
                const char* end = std::to_address(count.end());
                const auto parsed = std::from_chars(std::to_address(count.begin()), end, options.frames);
                if (parsed.ec != std::errc{} || parsed.ptr != end || options.frames == 0) {
                    return make_error(ErrorCode::InvalidArgument, "--frames needs a number of at least 1");
                }
            } else if (arg.starts_with('-') || arg.empty()) {
                return make_error(ErrorCode::InvalidArgument, "unknown option \"{}\"", arg);
            } else if (!options.game_folder.empty()) {
                return make_error(ErrorCode::InvalidArgument, "only one game can run, but {} was given too", arg);
            } else {
                options.game_folder = arg;
            }
        }
        return options;
    }
}  // namespace ge::player
