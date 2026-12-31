// The sample game's C++ code: a component that turns its entity, used by the truck's wheels.

#include "gengine/core/math/quat.hh"
#include "gengine/runtime/game_module.hh"
#include "gengine/scene/component_registry.hh"
#include "gengine/scene/components.hh"

namespace {
    struct Spin {
        ge::Vec3 axis{0.0f, 1.0f, 0.0f};  // in the entity's own space
        ge::f32 radians_per_second = 1.0f;
    };

    class Sample final : public ge::runtime::GameModule {
    public:
        void register_components() override {
            ge::scene::register_component<Spin>("Spin")
                .field("axis", &Spin::axis)
                .field("radians_per_second", &Spin::radians_per_second);
        }

        void update(ge::scene::World& world, ge::f32 dt, const ge::InputState& /*input*/) override {
            world.each<Spin, ge::scene::Transform>([&](ge::scene::Entity, const Spin& spin, ge::scene::Transform& t) {
                const ge::Quat turn = ge::from_axis_angle(spin.axis, spin.radians_per_second * dt);
                t.rotation = ge::normalize(t.rotation * turn);
            });
        }
    };
}  // namespace

GE_GAME_MODULE(Sample)
