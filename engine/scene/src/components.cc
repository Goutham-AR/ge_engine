#include "gengine/scene/components.hh"

#include "gengine/core/reflect.hh"

namespace ge::scene {
    void register_components() {
        reflect<Name>("Name").field("value", &Name::value);
        reflect<Transform>("Transform")
            .field("translation", &Transform::translation)
            .field("rotation", &Transform::rotation)
            .field("scale", &Transform::scale);
        reflect<MeshRenderer>("MeshRenderer")
            .field("mesh", &MeshRenderer::mesh)
            .field("texture", &MeshRenderer::texture)
            .field("base_color", &MeshRenderer::base_color);
        reflect<Camera>("Camera")
            .field("fov_y_radians", &Camera::fov_y_radians)
            .field("z_near", &Camera::z_near)
            .field("z_far", &Camera::z_far);
    }
}  // namespace ge::scene
