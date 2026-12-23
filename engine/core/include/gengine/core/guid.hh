#pragma once

#include <compare>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "gengine/core/types.hh"

namespace ge {
    // 128-bit identifier for assets. The null Guid (all zero) means "none".
    struct Guid {
        u64 hi = 0;
        u64 lo = 0;

        [[nodiscard]] constexpr bool valid() const { return hi != 0 || lo != 0; }
        friend constexpr bool operator==(const Guid&, const Guid&) = default;
        friend constexpr auto operator<=>(const Guid&, const Guid&) = default;

        // A new random Guid (never null).
        static Guid generate();
    };

    // 32 lowercase hex characters, hi first.
    std::string to_string(const Guid& guid);
    // Accepts exactly the form to_string produces.
    std::optional<Guid> parse_guid(std::string_view text);

    // Deterministic Guid for a sub-asset (a glTF's meshes, embedded images, ...): hashes the parent, kind and index.
    Guid derive_guid(const Guid& parent, std::string_view kind, u32 index);
}  // namespace ge

template <>
struct std::hash<ge::Guid> {
    std::size_t operator()(const ge::Guid& g) const noexcept {
        return static_cast<std::size_t>(g.hi ^ (g.lo * 0x9e3779b97f4a7c15ULL));
    }
};
