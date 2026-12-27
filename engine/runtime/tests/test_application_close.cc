// Needs a display: labelled "gpu" so CI (no GPU/display) skips it.
#include <doctest/doctest.h>

#include "gengine/runtime/application.hh"

namespace {
    // Asks to close every frame; refuses the first time.
    class StubbornApp final : public ge::Application {
    public:
        StubbornApp() : Application({.window = {.title = "close hook test", .width = 320, .height = 240}}) {}
        int updates = 0;
        int close_requests = 0;

    protected:
        void on_update(double /*dt*/) override {
            ++updates;
            quit();
        }
        bool on_close_requested() override {
            ++close_requests;
            return close_requests > 1;
        }
    };
}  // namespace

TEST_CASE("the application keeps running while close is refused") {
    StubbornApp app;
    CHECK(app.run() == 0);
    CHECK(app.close_requests == 2);
    CHECK(app.updates == 2);
}
