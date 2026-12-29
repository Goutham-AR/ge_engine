#pragma once

#include <span>
#include <string>

#include "gengine/scene/component_registry.hh"

namespace ge::scripting {
    // The TypeScript declarations (.d.ts) of everything a script can use, with the fields of the given components.
    std::string script_declarations(std::span<const scene::ComponentType> components);
}  // namespace ge::scripting
