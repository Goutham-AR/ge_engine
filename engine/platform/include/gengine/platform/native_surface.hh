#pragma once

namespace ge {
    // Opaque OS surface handle a graphics backend can build its swapchain on. On macOS this is a CAMetalLayer*.
    // Kept in its own header so graphics modules depend on this type only, not on Window or GLFW declarations.
    struct NativeSurface {
        void* metal_layer = nullptr;
    };
}  // namespace ge
