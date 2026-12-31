#include "gengine/runtime/render_extraction.hh"

#include <optional>

#include "gengine/core/math/mat4.hh"
#include "gengine/core/profile.hh"
#include "gengine/scene/components.hh"

namespace ge::runtime {
    bool extract_render_world(const scene::World& world, f32 aspect, renderer::RenderWorld& out) {
        GE_PROFILE_ZONE("runtime::extract_render_world");
        out.objects.clear();
        std::optional<Mat4> view;
        const scene::Camera* camera = nullptr;
        world.each<scene::Camera, scene::WorldTransform>(
            [&](scene::Entity, const scene::Camera& c, const scene::WorldTransform& t) {
                if (camera == nullptr) {
                    camera = &c;
                    view = inverse(t.matrix);
                    out.camera_position = transform_point(t.matrix, {});
                }
            });
        if (camera == nullptr || !view) {
            return false;
        }
        out.view = *view;
        out.projection = perspective_reverse_z(camera->fov_y_radians, aspect, camera->z_near, camera->z_far);
        extract_render_objects(world, out);
        return true;
    }

    void extract_render_objects(const scene::World& world, renderer::RenderWorld& out) {
        out.objects.clear();
        world.each<scene::WorldTransform, scene::MeshRenderer>(
            [&](scene::Entity, const scene::WorldTransform& t, const scene::MeshRenderer& m) {
                out.objects.push_back(renderer::RenderObject{.world = t.matrix,
                                                             .mesh = m.mesh,
                                                             .texture = m.texture,
                                                             .base_color = m.base_color,
                                                             .metallic = m.metallic,
                                                             .roughness = m.roughness});
            });
    }
}  // namespace ge::runtime
