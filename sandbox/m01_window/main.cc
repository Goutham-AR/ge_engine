#include <exception>

#include "gengine/core/log.hh"
#include "gengine/platform/window.hh"
#include "gengine/renderer/opengl/gl_api.hh"

int main() {
    try {
        ge::Window window({.title = "g_engine - Milestone 1", .width = 1280, .height = 720});

        if (!ge::gl::init(ge::Window::gl_proc_loader())) {
            return 1;
        }

        const auto size = window.framebuffer_size();
        ge::gl::set_viewport(0, 0, size.width, size.height);
        window.set_resize_callback([](ge::i32 new_width, ge::i32 new_height) {
            ge::gl::set_viewport(0, 0, new_width, new_height);
        });

        while (!window.should_close()) {
            window.poll_events();

            if (window.input().was_pressed(ge::Key::Escape)) {
                window.request_close();
            }

            ge::gl::clear({0.1f, 0.1f, 0.15f, 1.0f});
            window.swap_buffers();
        }
    } catch (const std::exception& error) {
        ge::Log::error("Fatal: {}", error.what());
        return 1;
    }

    return 0;
}
