#include "game_test_module.hh"

#include "gengine/runtime/game_module.hh"
#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"

namespace {
    // Known to the module only.
    struct Private {
        ge::f32 speed = 3.0f;
    };

    class TestModule final : public ge::runtime::GameModule {
    public:
        void register_components() override {
            ge::scene::register_component<TestCounter>("TestCounter")
                .field("starts", &TestCounter::starts)
                .field("fixed_updates", &TestCounter::fixed_updates)
                .field("updates", &TestCounter::updates)
                .field("forward", &TestCounter::forward)
                .field("clicked", &TestCounter::clicked)
                .field("note", &TestCounter::note);
            ge::scene::register_component<Private>("Private").field("speed", &Private::speed);
        }
        void start(ge::scene::World& world) override {
            world.each<TestCounter>([](ge::scene::Entity, TestCounter& counter) { ++counter.starts; });
        }
        void fixed_update(ge::scene::World& world, ge::f32 /*dt*/, const ge::InputState& input) override {
            world.each<TestCounter>([&](ge::scene::Entity, TestCounter& counter) {
                ++counter.fixed_updates;
                counter.forward = input.is_down(ge::Key::W);
            });
        }
        void update(ge::scene::World& world, ge::f32 dt, const ge::InputState& input) override {
            world.each<TestCounter>([&](ge::scene::Entity, TestCounter& counter) {
                ++counter.updates;
                counter.clicked = input.was_pressed(ge::MouseButton::Left);
            });
            // An engine component and one of its own in the same query.
            world.each<Private, ge::scene::Transform>(
                [&](ge::scene::Entity, const Private& p, ge::scene::Transform& t) { t.translation.y += p.speed * dt; });
        }
    };
}  // namespace

GE_GAME_MODULE(TestModule)
