#include "script_import.hh"

#include <system_error>
#include <utility>

#include "gengine/core/file_io.hh"
#include "process.hh"

namespace ge::cooker {
    namespace fs = std::filesystem;

    Result<assets::ScriptData> import_script(const fs::path& source_root, const std::string& relative,
                                             const fs::path& esbuild, const fs::path& temp) {
        if (esbuild.empty()) {
            return make_error(ErrorCode::Unsupported, "TypeScript needs esbuild (--esbuild <program>)");
        }
        std::error_code ec;
        const fs::path program = fs::absolute(esbuild, ec);
        const fs::path out = fs::absolute(temp, ec);
        // Running in the source folder keeps absolute paths out of the output, so it is the same on every machine.
        // The "./" keeps a file called "-x.ts" from being read as an option.
        const auto run = run_process(
            program,
            {"./" + relative, "--bundle", "--format=esm", "--platform=neutral", "--target=es2023", "--external:gengine",
             "--charset=utf8", "--log-level=error", "--color=false", "--outfile=" + out.string()},
            source_root);
        if (!run) {
            return std::unexpected(run.error());
        }
        if (run->exit_code != 0) {
            fs::remove(out, ec);
            return make_error(ErrorCode::InvalidArgument, "{}",
                              run->output.substr(0, run->output.find_last_not_of('\n') + 1));
        }
        auto code = read_text(out);
        fs::remove(out, ec);
        if (!code) {
            return std::unexpected(std::move(code.error()));
        }
        return assets::ScriptData{.name = relative, .code = std::move(*code)};
    }
}  // namespace ge::cooker
