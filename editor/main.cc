#include <cstdio>
#include <span>
#include <utility>

#include "editor_app.hh"
#include "options.hh"

int main(int argc, char** argv) {  // NOLINT(bugprone-exception-escape)
    const std::span<const char* const> args(argv, static_cast<std::size_t>(argc));
    auto options = ge::editor::parse_options(args.subspan(1), GE_COOKED_DIR);
    if (!options) {
        std::fprintf(stderr, "error: %s\n%s\n", options.error().message.c_str(), ge::editor::kUsage);
        return 2;
    }
    if (options->help) {
        std::printf("%s\n", ge::editor::kUsage);
        return 0;
    }
    ge::editor::EditorApp app(GE_SHADER_DIR, std::move(*options));
    const int code = app.run();
    return code != 0 ? code : app.exit_code();
}
