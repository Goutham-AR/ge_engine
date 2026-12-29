#include "process.hh"

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <system_error>

extern char** environ;  // NOLINT(readability-redundant-declaration): not in a header on macOS

namespace ge::cooker {
    namespace {
        std::string message(int code) { return std::generic_category().message(code); }

        // Reads until every copy of the write end is closed, which is when the program ends.
        std::string read_all(int fd) {
            std::string text;
            std::array<char, 4096> buffer{};
            while (true) {
                const ssize_t count = read(fd, buffer.data(), buffer.size());
                if (count > 0) {
                    text.append(buffer.data(), static_cast<std::size_t>(count));
                } else if (count == 0 || errno != EINTR) {
                    return text;
                }
            }
        }
    }  // namespace

    Result<ProcessResult> run_process(const std::filesystem::path& program, const std::vector<std::string>& args,
                                      const std::filesystem::path& working_dir) {
        std::array<int, 2> output{};
        if (pipe(output.data()) != 0) {
            return make_error(ErrorCode::IoError, "cannot run {}: {}", program.string(), message(errno));
        }
        posix_spawn_file_actions_t actions{};
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_adddup2(&actions, output[1], STDOUT_FILENO);
        posix_spawn_file_actions_adddup2(&actions, output[1], STDERR_FILENO);
        posix_spawn_file_actions_addclose(&actions, output[0]);
        posix_spawn_file_actions_addclose(&actions, output[1]);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"  // its replacement needs the macOS 26 SDK
        posix_spawn_file_actions_addchdir_np(&actions, working_dir.c_str());
#pragma GCC diagnostic pop

        std::vector<char*> argv{const_cast<char*>(program.c_str())};
        for (const std::string& arg : args) {
            argv.push_back(const_cast<char*>(arg.c_str()));
        }
        argv.push_back(nullptr);
        pid_t pid = 0;
        const int spawned = posix_spawn(&pid, program.c_str(), &actions, nullptr, argv.data(), environ);
        posix_spawn_file_actions_destroy(&actions);
        close(output[1]);
        if (spawned != 0) {
            close(output[0]);
            return make_error(ErrorCode::IoError, "cannot run {}: {}", program.string(), message(spawned));
        }

        ProcessResult result{.output = read_all(output[0])};
        close(output[0]);
        int status = 0;
        while (waitpid(pid, &status, 0) < 0) {
            if (errno != EINTR) {
                return make_error(ErrorCode::IoError, "cannot wait for {}: {}", program.string(), message(errno));
            }
        }
        if (!WIFEXITED(status)) {
            return make_error(ErrorCode::IoError, "{} was stopped by signal {}", program.string(), WTERMSIG(status));
        }
        result.exit_code = WEXITSTATUS(status);
        return result;
    }
}  // namespace ge::cooker
