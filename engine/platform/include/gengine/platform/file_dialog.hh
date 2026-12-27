#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace ge {
    struct FileDialogOptions {
        std::string title;
        std::string extension;            // without the dot; empty allows every file
        std::filesystem::path directory;  // where the dialog starts; empty lets the OS choose
        std::string default_name;         // save dialog only
    };

    // Native modal dialogs: they block until the user answers, and return nothing if the user cancels. Call them from
    // the main thread with a Window open, and not while recording a frame.
    std::optional<std::filesystem::path> open_file_dialog(const FileDialogOptions& options);
    std::optional<std::filesystem::path> save_file_dialog(const FileDialogOptions& options);
}  // namespace ge
