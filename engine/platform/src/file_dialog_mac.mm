// Objective-C++ (manual reference counting, no ARC).
#include "gengine/platform/file_dialog.hh"

#import <Cocoa/Cocoa.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

namespace ge {
    namespace {
        // NSOpenPanel derives from NSSavePanel, so both dialogs share this.
        std::optional<std::filesystem::path> run_panel(NSSavePanel* panel, const FileDialogOptions& options) {
            panel.message = [NSString stringWithUTF8String:options.title.c_str()];
            if (!options.extension.empty()) {
                UTType* type =
                    [UTType typeWithFilenameExtension:[NSString stringWithUTF8String:options.extension.c_str()]];
                if (type != nil) {
                    panel.allowedContentTypes = @[ type ];
                }
            }
            if (!options.directory.empty()) {
                panel.directoryURL = [NSURL fileURLWithPath:[NSString stringWithUTF8String:options.directory.c_str()]
                                                isDirectory:YES];
            }

            NSWindow* previous = NSApp.keyWindow;
            const NSModalResponse response = [panel runModal];
            [previous makeKeyAndOrderFront:nil];  // otherwise the window stays without keyboard focus
            if (response != NSModalResponseOK || panel.URL == nil) {
                return std::nullopt;
            }
            return std::filesystem::path(panel.URL.fileSystemRepresentation);
        }
    }  // namespace

    std::optional<std::filesystem::path> open_file_dialog(const FileDialogOptions& options) {
        @autoreleasepool {
            NSOpenPanel* panel = [NSOpenPanel openPanel];
            panel.canChooseFiles = YES;
            panel.canChooseDirectories = NO;
            panel.allowsMultipleSelection = NO;
            return run_panel(panel, options);
        }
    }

    std::optional<std::filesystem::path> save_file_dialog(const FileDialogOptions& options) {
        @autoreleasepool {
            NSSavePanel* panel = [NSSavePanel savePanel];
            panel.canCreateDirectories = YES;
            panel.nameFieldStringValue = [NSString stringWithUTF8String:options.default_name.c_str()];
            return run_panel(panel, options);
        }
    }
}  // namespace ge
