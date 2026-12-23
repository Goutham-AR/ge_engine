// Objective-C++ (manual reference counting, no ARC): the only place g_engine touches Cocoa / QuartzCore.
#include "gengine/platform/window.hh"

#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#import <Cocoa/Cocoa.h>
#import <QuartzCore/CAMetalLayer.h>

namespace ge {
    namespace detail {
        void release_metal_layer(void* layer) {
            if (layer != nullptr) {
                [static_cast<CAMetalLayer*>(layer) release];
            }
        }
    }  // namespace detail

    Result<NativeSurface> Window::native_surface() {
        if (metal_layer_ != nullptr) {
            return NativeSurface{.metal_layer = metal_layer_};
        }

        NSWindow* ns_window = glfwGetCocoaWindow(handle_);
        if (ns_window == nil || ns_window.contentView == nil) {
            return make_error(ErrorCode::PlatformError, "native_surface: window has no Cocoa content view");
        }

        CAMetalLayer* layer = [[CAMetalLayer alloc] init];  // +1, owned by this Window
        if (layer == nil) {
            return make_error(ErrorCode::PlatformError, "native_surface: failed to create CAMetalLayer");
        }
        layer.contentsScale = ns_window.backingScaleFactor;

        NSView* view = ns_window.contentView;
        view.wantsLayer = YES;
        view.layer = layer;  // the view retains it too

        metal_layer_ = layer;
        return NativeSurface{.metal_layer = metal_layer_};
    }
}  // namespace ge
