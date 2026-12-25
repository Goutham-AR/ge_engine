#pragma once

// Every source asset has a sidecar "<file>.meta" holding its GUID ("guid = <32 hex>"). The meta file
// is committed with the asset so the GUID, and every reference to it, survives renames and re-cooks.

#include <filesystem>

#include "gengine/core/error.hh"
#include "gengine/core/guid.hh"

namespace ge::assets {
    std::filesystem::path meta_path(const std::filesystem::path& source);
    // NotFound if there is no .meta; InvalidArgument if it is malformed.
    Result<Guid> read_meta(const std::filesystem::path& source);
    // Reads the GUID, or writes a new .meta if there is none. A malformed .meta is an error and is never
    // overwritten.
    Result<Guid> ensure_meta(const std::filesystem::path& source);
}  // namespace ge::assets
