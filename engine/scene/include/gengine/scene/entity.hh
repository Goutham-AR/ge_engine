#pragma once

#include "gengine/core/types.hh"

namespace ge::scene {
    // Generational entity id. A null Entity (generation 0) is never alive.
    struct Entity {
        u32 index = 0;
        u32 generation = 0;

        [[nodiscard]] constexpr bool valid() const { return generation != 0; }
        friend constexpr bool operator==(Entity, Entity) = default;
    };
}  // namespace ge::scene
