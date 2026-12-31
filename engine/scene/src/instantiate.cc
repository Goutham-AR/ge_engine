#include "gengine/scene/instantiate.hh"

#include "gengine/core/assert.hh"
#include "gengine/scene/components.hh"

namespace ge::scene {
    std::vector<Entity> instantiate(World& world, const assets::SceneData& scene, Entity parent) {
        std::vector<Entity> entities;
        entities.reserve(scene.nodes.size());
        const bool attach_roots = world.alive(parent);
        for (const assets::SceneNode& node : scene.nodes) {
            const Entity e = world.create();
            world.add<Name>(e, node.name);
            world.add<Transform>(e, node.translation, node.rotation, node.scale);
            if (node.parent >= 0) {
                // The cooked format guarantees parents precede children (checked on load).
                GE_ASSERT(static_cast<std::size_t>(node.parent) < entities.size());
                world.add<Parent>(e, entities[static_cast<std::size_t>(node.parent)]);
            } else if (attach_roots) {
                world.add<Parent>(e, parent);
            }
            if (node.mesh.valid()) {
                world.add<MeshRenderer>(e, node.mesh, node.texture, node.base_color, node.metallic, node.roughness);
            }
            entities.push_back(e);
        }
        return entities;
    }
}  // namespace ge::scene
