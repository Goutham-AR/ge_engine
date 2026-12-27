#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <span>

#include "gengine/core/error.hh"
#include "gengine/core/types.hh"
#include "gengine/platform/native_surface.hh"
#include "gengine/rhi/command_list.hh"
#include "gengine/rhi/types.hh"

namespace ge::rhi {
    // What Device::bindless_index returns for a stale handle, or for a resource shaders cannot read.
    inline constexpr u32 kNoBindlessIndex = ~0U;

    struct DeviceDesc {
#ifdef NDEBUG
        bool enable_validation = false;
#else
        bool enable_validation = true;
#endif
        std::optional<NativeSurface> surface;  // nullopt = headless device (no swapchain).
        u32 width = 0;
        u32 height = 0;
        bool vsync = true;
    };

    // What begin_frame hands the application for one frame.
    struct Frame {
        CommandList* cmd = nullptr;
        TextureHandle backbuffer;
        Format backbuffer_format = Format::Undefined;
        u32 width = 0;
        u32 height = 0;
    };

    // The GPU device and (optionally) its single swapchain. All resources are created, referenced and
    // destroyed through it; destruction is deferred until in-flight frames no longer use the resource.
    class Device {
    public:
        Device() = default;
        virtual ~Device() = default;
        Device(const Device&) = delete;
        Device& operator=(const Device&) = delete;
        Device(Device&&) = delete;
        Device& operator=(Device&&) = delete;

        virtual Result<BufferHandle> create_buffer(const BufferDesc& desc) = 0;
        // Blocking staged copy into the buffer.
        virtual Result<void> upload_buffer(BufferHandle buffer, std::span<const std::byte> data, u64 offset = 0) = 0;
        // Persistent mapping of a CpuToGpu / GpuToCpu buffer.
        virtual Result<std::span<std::byte>> mapped(BufferHandle buffer) = 0;
        // With initial data the texture is left in TextureState::ShaderRead, otherwise Undefined.
        virtual Result<TextureHandle> create_texture(const TextureDesc& desc,
                                                     std::span<const std::byte> initial = {}) = 0;
        virtual Result<SamplerHandle> create_sampler(const SamplerDesc& desc) = 0;
        virtual Result<PipelineHandle> create_graphics_pipeline(const PipelineDesc& desc) = 0;

        // Deferred destruction. Returns false for an invalid or stale handle.
        virtual bool destroy(BufferHandle buffer) = 0;
        virtual bool destroy(TextureHandle texture) = 0;
        virtual bool destroy(SamplerHandle sampler) = 0;
        virtual bool destroy(PipelineHandle pipeline) = 0;

        // Index into the global bindless arrays, passed to shaders via push constants. kNoBindlessIndex if the
        // handle is stale or the resource is not shader-readable.
        [[nodiscard]] virtual u32 bindless_index(BufferHandle buffer) const = 0;
        [[nodiscard]] virtual u32 bindless_index(TextureHandle texture) const = 0;
        [[nodiscard]] virtual u32 bindless_index(SamplerHandle sampler) const = 0;

        // nullopt = skip this frame (e.g. the window is minimised).
        virtual Result<std::optional<Frame>> begin_frame(u32 framebuffer_width, u32 framebuffer_height) = 0;
        virtual Result<void> end_frame() = 0;

        // Records and submits work, then blocks until the GPU finished it. For uploads and tests.
        virtual Result<void> submit_immediate(const std::function<void(CommandList&)>& record) = 0;
        virtual void wait_idle() = 0;

        [[nodiscard]] virtual u32 validation_error_count() const = 0;
        [[nodiscard]] virtual u64 frame_index() const = 0;
    };
}  // namespace ge::rhi
