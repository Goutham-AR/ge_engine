#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <type_traits>

#include "gengine/core/math/vec.hh"
#include "gengine/core/types.hh"
#include "gengine/rhi/handle.hh"

namespace ge::rhi {
    enum class Format : u8 { Undefined, RGBA8Unorm, RGBA8Srgb, BGRA8Srgb, BGRA8Unorm, D32Float };

    enum class BufferUsage : u8 { None = 0, Storage = 1, Index = 2, TransferSrc = 4, TransferDst = 8 };
    enum class TextureUsage : u8 {
        None = 0,
        Sampled = 1,
        ColorAttachment = 2,
        DepthAttachment = 4,
        TransferDst = 8,
        TransferSrc = 16,
    };

    template <typename E>
    concept RhiFlags = std::is_same_v<E, BufferUsage> || std::is_same_v<E, TextureUsage>;

    template <RhiFlags E>
    constexpr E operator|(E a, E b) {
        return static_cast<E>(static_cast<u8>(a) | static_cast<u8>(b));
    }
    template <RhiFlags E>
    constexpr E operator&(E a, E b) {
        return static_cast<E>(static_cast<u8>(a) & static_cast<u8>(b));
    }
    template <RhiFlags E>
    constexpr bool has_flag(E value, E flag) {
        return (value & flag) == flag;
    }

    enum class MemoryUsage : u8 { GpuOnly, CpuToGpu, GpuToCpu };
    enum class TextureState : u8 {
        Undefined,
        TransferDst,
        ShaderRead,
        ColorAttachment,
        DepthAttachment,
        Present,
        TransferSrc
    };
    enum class IndexType : u8 { U16, U32 };
    enum class CompareOp : u8 { Less, Greater, Always };
    enum class CullMode : u8 { None, Back };
    enum class FrontFace : u8 { CounterClockwise, Clockwise };
    // Alpha: colour is source-over with straight (not premultiplied) alpha; an opaque target stays opaque.
    enum class BlendMode : u8 { None, Alpha };
    enum class Filter : u8 { Nearest, Linear };
    enum class AddressMode : u8 { Repeat, ClampToEdge };

    struct BufferDesc {
        u64 size = 0;
        BufferUsage usage = BufferUsage::Storage;
        MemoryUsage memory = MemoryUsage::GpuOnly;
        std::string debug_name;
    };

    struct TextureDesc {
        u32 width = 0;
        u32 height = 0;
        Format format = Format::RGBA8Srgb;
        TextureUsage usage = TextureUsage::Sampled;
        std::string debug_name;
    };

    struct SamplerDesc {
        Filter filter = Filter::Linear;
        AddressMode address = AddressMode::Repeat;
    };

    struct PipelineDesc {
        std::filesystem::path vertex_spirv;
        std::filesystem::path fragment_spirv;
        Format color_format = Format::BGRA8Srgb;
        Format depth_format = Format::Undefined;       // Undefined = no depth attachment.
        CompareOp depth_compare = CompareOp::Greater;  // Reverse-Z is the engine default.
        bool depth_write = true;
        CullMode cull = CullMode::Back;
        FrontFace front_face = FrontFace::CounterClockwise;  // Clockwise suits mirroring transforms.
        BlendMode blend = BlendMode::None;
        std::string debug_name;
    };

    // A pixel rectangle; the origin is the top-left corner.
    struct Rect {
        i32 x = 0;
        i32 y = 0;
        u32 width = 0;
        u32 height = 0;
    };

    struct ColorAttachment {
        TextureHandle texture;
        Vec4 clear{0.0f, 0.0f, 0.0f, 1.0f};
    };

    struct DepthAttachment {
        TextureHandle texture;
        f32 clear = 0.0f;  // 0 is "far" with reverse-Z.
    };

    struct RenderingDesc {
        ColorAttachment color;
        std::optional<DepthAttachment> depth;
        u32 width = 0;
        u32 height = 0;
    };
}  // namespace ge::rhi
