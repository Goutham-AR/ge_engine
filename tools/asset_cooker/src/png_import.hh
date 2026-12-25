#pragma once

#include <cstddef>
#include <filesystem>
#include <span>

#include "gengine/assets/formats.hh"
#include "gengine/core/error.hh"

namespace ge::cooker {
    // Decodes PNG bytes to sRGB RGBA8. Unsupported if the bytes are not a PNG.
    Result<assets::TextureData> decode_png(std::span<const std::byte> bytes);
    Result<assets::TextureData> import_png(const std::filesystem::path& file);
}  // namespace ge::cooker
