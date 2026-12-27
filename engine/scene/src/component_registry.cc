#include "gengine/scene/component_registry.hh"

#include <algorithm>
#include <vector>

namespace ge::scene {
    namespace {
        // Function-local static: safe to use from other translation units' static initialisers.
        std::vector<ComponentType>& registry() {
            static std::vector<ComponentType> types;
            return types;
        }
    }  // namespace

    namespace detail {
        void add_component_type(const ComponentType& type) {
            if (std::ranges::find(registry(), type.info, &ComponentType::info) == registry().end()) {
                registry().push_back(type);
            }
        }
    }  // namespace detail

    std::span<const ComponentType> component_types() { return registry(); }

    const ComponentType* find_component_type(std::string_view name) {
        const auto it =
            std::ranges::find_if(registry(), [&](const ComponentType& type) { return type.info->name == name; });
        return it == registry().end() ? nullptr : &*it;
    }
}  // namespace ge::scene
