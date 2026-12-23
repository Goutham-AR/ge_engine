#include <doctest/doctest.h>

#include <type_traits>

#include "gengine/runtime/application.hh"

static_assert(!std::is_copy_constructible_v<ge::Application>);
static_assert(!std::is_move_constructible_v<ge::Application>);

namespace {
    class InitProbe : public ge::Application {
    public:
        using ge::Application::Application;
        bool init_called = false;

    protected:
        ge::Result<void> on_init() override {
            init_called = true;
            return {};
        }
    };
}  // namespace

TEST_CASE("run returns 1 and skips on_init when the window config is invalid") {
    ge::ApplicationConfig config;
    config.window.width = 0;
    InitProbe app(config);
    CHECK(app.run() == 1);
    CHECK_FALSE(app.init_called);
}
