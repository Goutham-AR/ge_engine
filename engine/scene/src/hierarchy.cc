#include "gengine/scene/hierarchy.hh"

#include <ranges>
#include <unordered_map>
#include <vector>

#include "gengine/core/log.hh"
#include "gengine/core/math/transform.hh"
#include "gengine/scene/components.hh"

namespace ge::scene {
    namespace {
        enum class State : u8 { Pending, Visiting, Done };

        struct Node {
            Entity entity;
            Mat4 local;
            Entity parent;  // null when the entity is a root
            State state = State::Pending;
            Mat4 world;
        };
    }  // namespace

    void update_world_transforms(World& world) {
        std::vector<Entity> missing;
        std::unordered_map<u32, Node> nodes;
        world.each<Transform>([&](Entity e, Transform& t) {
            nodes.emplace(
                e.index,
                Node{.entity = e,
                     .local = compose(Trs{.translation = t.translation, .rotation = t.rotation, .scale = t.scale})});
            if (!world.has<WorldTransform>(e)) {
                missing.push_back(e);
            }
        });
        for (const Entity e : missing) {
            world.add<WorldTransform>(e);
        }
        for (auto& [index, node] : nodes) {
            const Parent* parent = world.get<Parent>(node.entity);
            if (parent != nullptr && world.alive(parent->entity) && world.has<Transform>(parent->entity)) {
                node.parent = parent->entity;
            }
        }

        // Resolve each chain iteratively (no recursion, so deep hierarchies cannot overflow the stack).
        std::vector<Node*> chain;
        for (auto& [index, start] : nodes) {
            Node* node = &start;
            while (node->state == State::Pending) {
                node->state = State::Visiting;
                chain.push_back(node);
                if (!node->parent.valid()) {
                    break;
                }
                Node& up = nodes.at(node->parent.index);
                if (up.state == State::Visiting) {
                    Log::warn("scene: parent cycle at entity {}; treating it as a root", node->entity.index);
                    node->parent = Entity{};
                    break;
                }
                node = &up;
            }
            // chain runs child -> ancestor; resolve from the top down.
            for (Node* n : std::views::reverse(chain)) {
                n->world = n->parent.valid() ? nodes.at(n->parent.index).world * n->local : n->local;
                n->state = State::Done;
            }
            chain.clear();
        }

        for (const auto& [index, node] : nodes) {
            world.get<WorldTransform>(node.entity)->matrix = node.world;
        }
    }

    std::vector<Entity> descendants(const World& world, Entity root) {
        if (!world.alive(root)) {
            return {};
        }
        std::unordered_map<u32, std::vector<Entity>> children;
        world.each<Parent>([&](Entity e, const Parent& p) { children[p.entity.index].push_back(e); });

        std::vector<Entity> found{root};
        for (std::size_t i = 0; i < found.size(); ++i) {
            const Entity e = found[i];
            const auto it = children.find(e.index);
            if (it == children.end()) {
                continue;
            }
            for (const Entity child : it->second) {
                // children is keyed by index only; a child whose Parent names an older generation is not ours.
                // root itself is its own descendant only in a cycle.
                if (child != root && world.get<Parent>(child)->entity == e) {
                    found.push_back(child);
                }
            }
            children.erase(it);  // guards against cycles
        }
        found.erase(found.begin());
        return found;
    }

    u32 destroy_hierarchy(World& world, Entity root) {
        const std::vector<Entity> below = descendants(world, root);
        u32 count = world.destroy(root) ? 1U : 0U;
        for (const Entity e : below) {
            count += world.destroy(e) ? 1U : 0U;
        }
        return count;
    }
}  // namespace ge::scene
