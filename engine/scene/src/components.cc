#include "gengine/scene/components.hh"

#include "gengine/scene/component_registry.hh"

namespace ge::scene {
    void register_components() {
        register_component<Name>("Name", {.removable = false}).field("value", &Name::value);
        register_component<Transform>("Transform", {.removable = false})
            .field("translation", &Transform::translation)
            .field("rotation", &Transform::rotation)
            .field("scale", &Transform::scale);
        register_component<MeshRenderer>("MeshRenderer")
            .field("mesh", &MeshRenderer::mesh, "asset:mesh")
            .field("texture", &MeshRenderer::texture, "asset:texture")
            .field("base_color", &MeshRenderer::base_color, "color")
            .field("metallic", &MeshRenderer::metallic, "unit_interval")
            .field("roughness", &MeshRenderer::roughness, "unit_interval");
        register_component<Camera>("Camera")
            .field("fov_y_radians", &Camera::fov_y_radians, "radians")
            .field("z_near", &Camera::z_near)
            .field("z_far", &Camera::z_far);
        register_component<Script>("Script").field("script", &Script::script, "asset:script");
    }
}  // namespace ge::scene
