#pragma once

#include <filesystem>

#include "gengine/core/error.hh"

namespace ge {
    // The running program's file: absolute, with symbolic links resolved.
    Result<std::filesystem::path> executable_path();
}  // namespace ge
