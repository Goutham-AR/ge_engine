#pragma once

#include <filesystem>
#include <functional>
#include <optional>

#include "gengine/core/error.hh"

namespace ge::editor {
    // Shows a save dialog. Empty if the user cancelled.
    using SaveDialog = std::function<std::optional<std::filesystem::path>()>;

    // Where to save: the scene's own file, exactly as it was opened, or what the dialog returns if there is none yet or
    // ask is true. Empty if the user cancelled.
    // A path from the dialog gets ".scene" if it lacks it. InvalidArgument if that names an existing file, because the
    // dialog has not asked about replacing that one.
    Result<std::optional<std::filesystem::path>> choose_save_path(const std::optional<std::filesystem::path>& current,
                                                                  bool ask, const SaveDialog& dialog);
}  // namespace ge::editor
