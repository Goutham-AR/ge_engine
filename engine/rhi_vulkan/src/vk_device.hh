#pragma once

// Private to rhi_vulkan (and its tests): the Vulkan implementation of rhi::Device.

#include <volk.h>

#include <atomic>
#include <filesystem>
#include <memory>
#include <optional>

#include <vk_mem_alloc.h>

#include "bindless_slots.hh"
#include "gengine/rhi/deferred_deletion.hh"
#include "gengine/rhi/device.hh"
#include "gengine/rhi/handle_pool.hh"
#include "gengine/rhi_vulkan/requirements.hh"
#include "vk_command_list.hh"
#include "vk_resources.hh"
#include "vk_swapchain.hh"

namespace ge::rhi::vulkan {
    inline constexpr u32 kMaxBindlessTextures = 4096;
    inline constexpr u32 kMaxBindlessBuffers = 4096;
    inline constexpr u32 kMaxBindlessSamplers = 64;

    // Global bindless bindings (set 0), shared by every pipeline through one pipeline layout.
    inline constexpr u32 kBindingTextures = 0;
    inline constexpr u32 kBindingSamplers = 1;
    inline constexpr u32 kBindingBuffers = 2;

    // Validation errors raised by every VulkanDevice in this process, including during destruction (leaked
    // objects are only reported by vkDestroyDevice). Tests compare it before and after a device's lifetime.
    [[nodiscard]] u32 process_validation_error_count();

    class VulkanDevice final : public Device {
    public:
        static Result<std::unique_ptr<VulkanDevice>> create(const DeviceDesc& desc,
                                                            const std::filesystem::path& driver = {});
        ~VulkanDevice() override;

        VulkanDevice(const VulkanDevice&) = delete;
        VulkanDevice& operator=(const VulkanDevice&) = delete;
        VulkanDevice(VulkanDevice&&) = delete;
        VulkanDevice& operator=(VulkanDevice&&) = delete;

        Result<BufferHandle> create_buffer(const BufferDesc& desc) override;
        Result<void> upload_buffer(BufferHandle buffer, std::span<const std::byte> data, u64 offset) override;
        Result<std::span<std::byte>> mapped(BufferHandle buffer) override;
        Result<TextureHandle> create_texture(const TextureDesc& desc, std::span<const std::byte> initial) override;
        Result<SamplerHandle> create_sampler(const SamplerDesc& desc) override;
        Result<PipelineHandle> create_graphics_pipeline(const PipelineDesc& desc) override;

        bool destroy(BufferHandle buffer) override;
        bool destroy(TextureHandle texture) override;
        bool destroy(SamplerHandle sampler) override;
        bool destroy(PipelineHandle pipeline) override;

        [[nodiscard]] u32 bindless_index(BufferHandle buffer) const override;
        [[nodiscard]] u32 bindless_index(TextureHandle texture) const override;
        [[nodiscard]] u32 bindless_index(SamplerHandle sampler) const override;

        Result<std::optional<Frame>> begin_frame(u32 framebuffer_width, u32 framebuffer_height) override;
        Result<void> end_frame() override;
        Result<void> submit_immediate(const std::function<void(CommandList&)>& record) override;
        void wait_idle() override;

        [[nodiscard]] u32 validation_error_count() const override { return validation_errors_.load(); }
        [[nodiscard]] u64 frame_index() const override { return frame_index_; }

        [[nodiscard]] VkInstance vk_instance() const { return instance_; }
        [[nodiscard]] u64 pending_deletions() const { return deletion_queue_.size(); }
        [[nodiscard]] VkDevice vk_device() const { return device_; }
        [[nodiscard]] VkPhysicalDevice vk_physical_device() const { return physical_device_; }
        [[nodiscard]] VkPipelineLayout pipeline_layout() const { return pipeline_layout_; }
        [[nodiscard]] VkDescriptorSet bindless_set() const { return bindless_set_; }

        // Live-resource lookups for command recording; nullptr for stale handles.
        [[nodiscard]] const VulkanBuffer* buffer(BufferHandle handle) const { return buffers_.get(handle); }
        [[nodiscard]] const VulkanTexture* texture(TextureHandle handle) const { return textures_.get(handle); }
        [[nodiscard]] const VulkanPipeline* pipeline(PipelineHandle handle) const { return pipelines_.get(handle); }

    private:
        VulkanDevice() = default;

        Result<void> create_instance(bool enable_validation);
        Result<void> pick_physical_device();
        Result<void> create_logical_device();
        Result<void> create_allocator();
        Result<void> create_bindless_layout();
        Result<void> create_immediate_context();
        Result<void> create_surface(const NativeSurface& surface);
        Result<void> create_frame_slots();
        Result<void> recreate_swapchain(u32 fb_width, u32 fb_height);
        void destroy_swapchain_images();
        void destroy_swapchain();
        void release_live_resources();

        // Raw VMA buffer for internal use (staging); not registered in the handle pool.
        Result<VulkanBuffer> allocate_buffer(u64 size, VkBufferUsageFlags usage, MemoryUsage memory);
        void set_debug_name(VkObjectType type, u64 handle, const std::string& name) const;
        void write_storage_buffer_descriptor(const VulkanBuffer& buffer) const;
        void write_texture_descriptor(const VulkanTexture& texture) const;
        void write_sampler_descriptor(const VulkanSampler& sampler) const;

        static VKAPI_ATTR VkBool32 VKAPI_CALL debug_callback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                                             VkDebugUtilsMessageTypeFlagsEXT types,
                                                             const VkDebugUtilsMessengerCallbackDataEXT* data,
                                                             void* user_data);

        VkInstance instance_ = VK_NULL_HANDLE;
        VkDebugUtilsMessengerEXT messenger_ = VK_NULL_HANDLE;
        VkPhysicalDevice physical_device_ = VK_NULL_HANDLE;
        VkDevice device_ = VK_NULL_HANDLE;
        VkQueue queue_ = VK_NULL_HANDLE;
        u32 queue_family_ = 0;
        bool has_portability_subset_ = false;
        VmaAllocator allocator_ = VK_NULL_HANDLE;

        VkDescriptorSetLayout bindless_layout_ = VK_NULL_HANDLE;
        VkDescriptorPool bindless_pool_ = VK_NULL_HANDLE;
        VkDescriptorSet bindless_set_ = VK_NULL_HANDLE;
        VkPipelineLayout pipeline_layout_ = VK_NULL_HANDLE;
        BindlessCounts bindless_counts_{};  // device-capped in pick_physical_device, fitted in create_bindless_layout
        u32 max_per_set_descriptors_ = 0;

        BindlessSlots texture_slots_;
        BindlessSlots buffer_slots_;
        BindlessSlots sampler_slots_;
        HandlePool<VulkanBuffer, BufferTag> buffers_;
        HandlePool<VulkanTexture, TextureTag> textures_;
        HandlePool<VulkanSampler, SamplerTag> samplers_;
        HandlePool<VulkanPipeline, PipelineTag> pipelines_;

        VkCommandPool immediate_pool_ = VK_NULL_HANDLE;
        VkCommandBuffer immediate_cmd_ = VK_NULL_HANDLE;
        VkFence immediate_fence_ = VK_NULL_HANDLE;
        bool in_immediate_ = false;

        std::unique_ptr<SwapchainState> swapchain_;    // null = headless
        std::optional<VulkanCommandList> frame_list_;  // recording list of the open frame

        DeferredDeletionQueue deletion_queue_;
        u64 frame_index_ = 0;
        std::atomic<u32> validation_errors_{0};
    };
}  // namespace ge::rhi::vulkan
