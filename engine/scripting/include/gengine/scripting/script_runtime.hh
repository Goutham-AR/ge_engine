#pragma once

// Runs scripts on entities. A script is one JavaScript module whose default export is a class:
//   export default class Spin implements Script {
//       constructor(private readonly entity: Entity) {}
//       update(dt: number): void { ... }
//   }
// Every entity with a scene::Script component gets its own instance, created just before its first update.

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"
#include "gengine/core/types.hh"
#include "gengine/platform/input.hh"
#include "gengine/scene/world.hh"

namespace ge::scripting {
    struct ScriptRuntimeConfig {
        std::size_t memory_limit = std::size_t{256} * 1024 * 1024;
        // One call into a script that takes longer is stopped, and counts as an error in that script.
        std::chrono::milliseconds time_limit{5000};
    };

    // The rest of the engine only sees this interface, so the JavaScript engine can be replaced.
    class ScriptRuntime {
    public:
        ScriptRuntime() = default;
        virtual ~ScriptRuntime() = default;
        ScriptRuntime(const ScriptRuntime&) = delete;
        ScriptRuntime& operator=(const ScriptRuntime&) = delete;
        ScriptRuntime(ScriptRuntime&&) = delete;
        ScriptRuntime& operator=(ScriptRuntime&&) = delete;

        // Runs the module's top level and keeps its default export. Loading a guid again replaces the script; its
        // instances start over. name is used in error messages.
        virtual Result<void> load(const Guid& guid, std::string_view name, std::string_view code) = 0;
        [[nodiscard]] virtual bool loaded(const Guid& guid) const = 0;

        // Creates missing instances, drops those whose entity or component is gone, and updates all others. Always pass
        // the same world, and not while iterating over it.
        // Returns what went wrong. A failed instance is not updated again, so each failure is returned once.
        virtual std::vector<std::string> update(scene::World& world, f32 dt, const InputState& input) = 0;
    };

    Result<std::unique_ptr<ScriptRuntime>> create_script_runtime(const ScriptRuntimeConfig& config = {});
}  // namespace ge::scripting
