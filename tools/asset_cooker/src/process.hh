#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "gengine/core/error.hh"

namespace ge::cooker {
    struct ProcessResult {
        int exit_code = 0;
        std::string output;  // stdout and stderr together
    };

    // Runs a program in a folder, without a shell, and waits for it. IoError if it cannot start or is killed.
    Result<ProcessResult> run_process(const std::filesystem::path& program, const std::vector<std::string>& args,
                                      const std::filesystem::path& working_dir);
}  // namespace ge::cooker
