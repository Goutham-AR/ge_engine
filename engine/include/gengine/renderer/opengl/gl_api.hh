#pragma once

#include "gengine/core/types.hh"
#include "gengine/platform/window.hh"

namespace ge::gl {
    struct Color {
        f32 r;
        f32 g;
        f32 b;
        f32 a;
    };

    // Loads OpenGL function pointers for the context that is current on this thread.
    // Returns false (and logs) on failure.
    bool init(ProcLoader loader);

    void set_viewport(i32 x, i32 y, i32 width, i32 height);
    void clear(const Color& color);
}  // namespace ge::gl
