#include "png_import.hh"

#include <array>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

#include <stb_image.h>

namespace ge::cooker {
    namespace {
        constexpr std::array<unsigned char, 8> kPngSignature{0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};

        struct StbiDeleter {
            void operator()(unsigned char* pixels) const { stbi_image_free(pixels); }
        };
    }  // namespace

    Result<assets::TextureData> decode_png(std::span<const std::byte> bytes) {
        if (bytes.size() < kPngSignature.size() ||
            std::memcmp(bytes.data(), kPngSignature.data(), kPngSignature.size()) != 0) {
            return make_error(ErrorCode::Unsupported, "not a PNG image (only PNG is supported)");
        }
        if (bytes.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
            return make_error(ErrorCode::InvalidArgument, "PNG too large");
        }
        int width = 0;
        int height = 0;
        int channels = 0;
        const std::unique_ptr<unsigned char, StbiDeleter> pixels{
            stbi_load_from_memory(reinterpret_cast<const unsigned char*>(bytes.data()), static_cast<int>(bytes.size()),
                                  &width, &height, &channels, 4)};
        if (!pixels) {
            return make_error(ErrorCode::InvalidArgument, "cannot decode PNG: {}", stbi_failure_reason());
        }
        if (width <= 0 || height <= 0 || std::cmp_greater(width, assets::kMaxTextureExtent) ||
            std::cmp_greater(height, assets::kMaxTextureExtent)) {
            return make_error(ErrorCode::Unsupported, "PNG is {}x{}; textures must be 1..{} per side", width, height,
                              assets::kMaxTextureExtent);
        }
        assets::TextureData texture{.width = static_cast<u32>(width), .height = static_cast<u32>(height), .srgb = true};
        const auto* begin = reinterpret_cast<const std::byte*>(pixels.get());
        texture.rgba8.assign(begin, begin + static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
        return texture;
    }

    Result<assets::TextureData> import_png(const std::filesystem::path& file) {
        std::ifstream in{file, std::ios::binary};
        if (!in) {
            return make_error(ErrorCode::IoError, "cannot read");
        }
        const std::vector<char> data{std::istreambuf_iterator<char>(in), {}};
        return decode_png(std::as_bytes(std::span{data}));
    }
}  // namespace ge::cooker
