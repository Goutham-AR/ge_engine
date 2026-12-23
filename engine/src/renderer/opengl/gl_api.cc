#include "gengine/renderer/opengl/gl_api.hh"

#include <glad/gl.h>

#include "gengine/core/log.hh"

namespace ge::gl {
    bool init(ProcLoader loader) {
        const int version = gladLoadGL(loader);
        if (version == 0) {
            Log::error("Failed to load OpenGL function pointers");
            return false;
        }

        Log::info("OpenGL {} | {} | {}", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                  reinterpret_cast<const char*>(glGetString(GL_RENDERER)),
                  reinterpret_cast<const char*>(glGetString(GL_VENDOR)));
        return true;
    }

    void set_viewport(i32 x, i32 y, i32 width, i32 height) { glViewport(x, y, width, height); }

    void clear(const Color& color) {
        glClearColor(color.r, color.g, color.b, color.a);
        glClear(GL_COLOR_BUFFER_BIT);
    }
}  // namespace ge::gl
