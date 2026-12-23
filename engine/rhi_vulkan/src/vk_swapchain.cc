// VulkanDevice: surface, swapchain and the frames-in-flight loop.

#include <algorithm>
#include <vector>

#include "gengine/core/assert.hh"
#include "gengine/core/log.hh"
#include "gengine/core/profile.hh"
#include "vk_device.hh"

namespace ge::rhi::vulkan {
    namespace {
        std::unexpected<Error> vk_error(std::string_view what, VkResult result) {
            return make_error(ErrorCode::PlatformError, "{} failed (VkResult {})", what, static_cast<int>(result));
        }

        VkSurfaceFormatKHR choose_format(const std::vector<VkSurfaceFormatKHR>& formats) {
            for (const VkFormat wanted : {VK_FORMAT_B8G8R8A8_SRGB, VK_FORMAT_B8G8R8A8_UNORM}) {
                for (const auto& f : formats) {
                    if (f.format == wanted && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                        return f;
                    }
                }
            }
            return formats.front();
        }

        VkPresentModeKHR choose_present_mode(const std::vector<VkPresentModeKHR>& modes, bool vsync) {
            if (!vsync) {
                for (const VkPresentModeKHR wanted : {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR}) {
                    if (std::ranges::find(modes, wanted) != modes.end()) {
                        return wanted;
                    }
                }
            }
            return VK_PRESENT_MODE_FIFO_KHR;  // always supported
        }
    }  // namespace

    Result<void> VulkanDevice::create_surface(const NativeSurface& surface) {
        if (surface.metal_layer == nullptr) {
            return make_error(ErrorCode::InvalidArgument, "create_device: NativeSurface has no CAMetalLayer");
        }
        swapchain_ = std::make_unique<SwapchainState>();
        const VkMetalSurfaceCreateInfoEXT info{.sType = VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT,
                                               .pLayer = static_cast<CAMetalLayer*>(surface.metal_layer)};
        if (const VkResult result = vkCreateMetalSurfaceEXT(instance_, &info, nullptr, &swapchain_->surface);
            result != VK_SUCCESS) {
            return vk_error("vkCreateMetalSurfaceEXT", result);
        }
        return {};
    }

    Result<void> VulkanDevice::create_frame_slots() {
        for (FrameSlot& slot : swapchain_->frames) {
            const VkCommandPoolCreateInfo pool_info{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                                    .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                                                    .queueFamilyIndex = queue_family_};
            if (const VkResult result = vkCreateCommandPool(device_, &pool_info, nullptr, &slot.pool);
                result != VK_SUCCESS) {
                return vk_error("vkCreateCommandPool", result);
            }
            const VkCommandBufferAllocateInfo alloc{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                                    .commandPool = slot.pool,
                                                    .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                                                    .commandBufferCount = 1};
            if (const VkResult result = vkAllocateCommandBuffers(device_, &alloc, &slot.cmd); result != VK_SUCCESS) {
                return vk_error("vkAllocateCommandBuffers", result);
            }
            // Signalled so the first wait on each slot returns immediately.
            const VkFenceCreateInfo fence_info{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                                               .flags = VK_FENCE_CREATE_SIGNALED_BIT};
            if (const VkResult result = vkCreateFence(device_, &fence_info, nullptr, &slot.fence);
                result != VK_SUCCESS) {
                return vk_error("vkCreateFence", result);
            }
            const VkSemaphoreCreateInfo sem_info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
            if (const VkResult result = vkCreateSemaphore(device_, &sem_info, nullptr, &slot.image_acquired);
                result != VK_SUCCESS) {
                return vk_error("vkCreateSemaphore", result);
            }
        }
        return {};
    }

    // Image views are destroyed directly: callers wait for the device to be idle first.
    void VulkanDevice::destroy_swapchain_images() {
        for (const TextureHandle handle : swapchain_->images) {
            if (auto texture = textures_.remove(handle)) {
                vkDestroyImageView(device_, texture->view, nullptr);
            }
        }
        swapchain_->images.clear();
        for (VkSemaphore semaphore : swapchain_->render_finished) {
            vkDestroySemaphore(device_, semaphore, nullptr);
        }
        swapchain_->render_finished.clear();
    }

    void VulkanDevice::destroy_swapchain() {
        if (!swapchain_) {
            return;
        }
        destroy_swapchain_images();
        vkDestroySwapchainKHR(device_, swapchain_->swapchain, nullptr);
        for (FrameSlot& slot : swapchain_->frames) {
            vkDestroySemaphore(device_, slot.image_acquired, nullptr);
            vkDestroyFence(device_, slot.fence, nullptr);
            vkDestroyCommandPool(device_, slot.pool, nullptr);
        }
        swapchain_->swapchain = VK_NULL_HANDLE;
    }

    Result<void> VulkanDevice::recreate_swapchain(u32 fb_width, u32 fb_height) {
        SwapchainState& sc = *swapchain_;
        VkSurfaceCapabilitiesKHR caps{};
        if (const VkResult result = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical_device_, sc.surface, &caps);
            result != VK_SUCCESS) {
            return vk_error("vkGetPhysicalDeviceSurfaceCapabilitiesKHR", result);
        }
        // 0xFFFFFFFF means "the swapchain decides the size" (MoltenVK reports the layer's size instead).
        const std::optional<Extent> current =
            caps.currentExtent.width == ~0u
                ? std::nullopt
                : std::optional<Extent>{Extent{.width = caps.currentExtent.width, .height = caps.currentExtent.height}};
        const auto extent = compute_swapchain_extent(
            fb_width, fb_height, {.width = caps.minImageExtent.width, .height = caps.minImageExtent.height},
            {.width = caps.maxImageExtent.width, .height = caps.maxImageExtent.height}, current);
        if (!extent) {
            return {};  // minimized: keep the old swapchain, stay dirty, skip frames
        }

        u32 count = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device_, sc.surface, &count, nullptr);
        std::vector<VkSurfaceFormatKHR> formats(count);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physical_device_, sc.surface, &count, formats.data());
        vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device_, sc.surface, &count, nullptr);
        std::vector<VkPresentModeKHR> modes(count);
        vkGetPhysicalDeviceSurfacePresentModesKHR(physical_device_, sc.surface, &count, modes.data());
        if (formats.empty()) {
            return make_error(ErrorCode::Unsupported, "Surface reports no formats");
        }
        const VkSurfaceFormatKHR format = choose_format(formats);

        u32 image_count = caps.minImageCount + 1;
        if (caps.maxImageCount > 0) {
            image_count = std::min(image_count, caps.maxImageCount);
        }
        const VkCompositeAlphaFlagBitsKHR alpha =
            (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0
                ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
                : static_cast<VkCompositeAlphaFlagBitsKHR>(caps.supportedCompositeAlpha &
                                                           (~caps.supportedCompositeAlpha + 1));  // lowest set bit

        vkDeviceWaitIdle(device_);  // old images may still be in flight
        destroy_swapchain_images();
        const VkSwapchainKHR old = sc.swapchain;
        const VkSwapchainCreateInfoKHR info{
            .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
            .surface = sc.surface,
            .minImageCount = image_count,
            .imageFormat = format.format,
            .imageColorSpace = format.colorSpace,
            .imageExtent = {extent->width, extent->height},
            .imageArrayLayers = 1,
            .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
            .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
            .preTransform = caps.currentTransform,
            .compositeAlpha = alpha,
            .presentMode = choose_present_mode(modes, sc.vsync),
            .clipped = VK_TRUE,
            .oldSwapchain = old};
        const VkResult created = vkCreateSwapchainKHR(device_, &info, nullptr, &sc.swapchain);
        vkDestroySwapchainKHR(device_, old, nullptr);
        if (created != VK_SUCCESS) {
            sc.swapchain = VK_NULL_HANDLE;
            return vk_error("vkCreateSwapchainKHR", created);
        }
        sc.format = format.format;
        sc.extent = *extent;
        sc.framebuffer = {.width = fb_width, .height = fb_height};

        vkGetSwapchainImagesKHR(device_, sc.swapchain, &count, nullptr);
        std::vector<VkImage> images(count);
        vkGetSwapchainImagesKHR(device_, sc.swapchain, &count, images.data());
        const VkSemaphoreCreateInfo sem_info{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        for (VkImage image : images) {
            VulkanTexture texture{
                .image = image, .format = sc.format, .width = extent->width, .height = extent->height};
            const VkImageViewCreateInfo view_info{
                .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                .image = image,
                .viewType = VK_IMAGE_VIEW_TYPE_2D,
                .format = sc.format,
                .subresourceRange = {.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT, .levelCount = 1, .layerCount = 1}};
            if (const VkResult result = vkCreateImageView(device_, &view_info, nullptr, &texture.view);
                result != VK_SUCCESS) {
                return vk_error("vkCreateImageView (swapchain)", result);
            }
            sc.images.push_back(textures_.insert(texture));
            VkSemaphore semaphore = VK_NULL_HANDLE;
            if (const VkResult result = vkCreateSemaphore(device_, &sem_info, nullptr, &semaphore);
                result != VK_SUCCESS) {
                return vk_error("vkCreateSemaphore", result);
            }
            sc.render_finished.push_back(semaphore);
        }
        sc.dirty = false;
        Log::info("Swapchain {}x{}, {} images", extent->width, extent->height, images.size());
        return {};
    }

    Result<std::optional<Frame>> VulkanDevice::begin_frame(u32 framebuffer_width, u32 framebuffer_height) {
        GE_PROFILE_ZONE("rhi::begin_frame");
        if (!swapchain_) {
            return make_error(ErrorCode::InvalidArgument, "begin_frame: device was created without a surface");
        }
        GE_ASSERT(!frame_list_.has_value(), "begin_frame: previous frame was not ended");
        SwapchainState& sc = *swapchain_;
        FrameSlot& slot = sc.frames[frame_index_ % kFramesInFlight];

        if (const VkResult result = vkWaitForFences(device_, 1, &slot.fence, VK_TRUE, UINT64_MAX);
            result != VK_SUCCESS) {
            return vk_error("vkWaitForFences", result);
        }
        // This slot's fence covers frame_index_ - kFramesInFlight, and the queue completes in order, so every
        // deletion queued up to that frame is no longer referenced by the GPU.
        if (frame_index_ >= kFramesInFlight) {
            deletion_queue_.collect(frame_index_ - kFramesInFlight);
        }

        if (framebuffer_width == 0 || framebuffer_height == 0) {
            return std::optional<Frame>{};  // minimized
        }
        if (sc.dirty || sc.swapchain == VK_NULL_HANDLE ||
            sc.framebuffer != Extent{.width = framebuffer_width, .height = framebuffer_height}) {
            if (auto r = recreate_swapchain(framebuffer_width, framebuffer_height); !r) {
                return std::unexpected(r.error());
            }
            if (sc.dirty) {
                return std::optional<Frame>{};  // surface reported a zero extent
            }
        }

        const VkResult acquired = vkAcquireNextImageKHR(device_, sc.swapchain, UINT64_MAX, slot.image_acquired,
                                                        VK_NULL_HANDLE, &sc.image_index);
        if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
            sc.dirty = true;
            return std::optional<Frame>{};  // fence not reset: the slot stays usable next frame
        }
        if (acquired == VK_SUBOPTIMAL_KHR) {
            sc.dirty = true;  // still usable: present this frame, rebuild before the next
        } else if (acquired != VK_SUCCESS) {
            return vk_error("vkAcquireNextImageKHR", acquired);
        }
        vkResetCommandPool(device_, slot.pool, 0);
        const VkCommandBufferBeginInfo begin{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                             .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        if (const VkResult result = vkBeginCommandBuffer(slot.cmd, &begin); result != VK_SUCCESS) {
            return vk_error("vkBeginCommandBuffer", result);
        }
        vkCmdBindDescriptorSets(slot.cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout_, 0, 1, &bindless_set_, 0,
                                nullptr);
        VulkanCommandList& list = frame_list_.emplace(*this, slot.cmd);
        return std::optional<Frame>{Frame{.cmd = &list,
                                          .backbuffer = sc.images[sc.image_index],
                                          .backbuffer_format = from_vk_format(sc.format),
                                          .width = sc.extent.width,
                                          .height = sc.extent.height}};
    }

    Result<void> VulkanDevice::end_frame() {
        GE_PROFILE_ZONE("rhi::end_frame");
        if (!swapchain_ || !frame_list_) {
            return make_error(ErrorCode::InvalidArgument, "end_frame: no frame is open");
        }
        SwapchainState& sc = *swapchain_;
        FrameSlot& slot = sc.frames[frame_index_ % kFramesInFlight];
        frame_list_.reset();
        ++frame_index_;  // a failed submit below is unrecoverable (device lost); the frame counts as used

        if (const VkResult result = vkEndCommandBuffer(slot.cmd); result != VK_SUCCESS) {
            return vk_error("vkEndCommandBuffer", result);
        }
        VkSemaphore render_finished = sc.render_finished[sc.image_index];
        // ALL_COMMANDS matches the ALL_COMMANDS source stage of the Undefined/Present barriers (state_info).
        const VkSemaphoreSubmitInfo wait{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                                         .semaphore = slot.image_acquired,
                                         .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
        const VkSemaphoreSubmitInfo signal{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                                           .semaphore = render_finished,
                                           .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
        const VkCommandBufferSubmitInfo cmd_info{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
                                                 .commandBuffer = slot.cmd};
        const VkSubmitInfo2 submit{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
                                   .waitSemaphoreInfoCount = 1,
                                   .pWaitSemaphoreInfos = &wait,
                                   .commandBufferInfoCount = 1,
                                   .pCommandBufferInfos = &cmd_info,
                                   .signalSemaphoreInfoCount = 1,
                                   .pSignalSemaphoreInfos = &signal};
        // Reset only now: any failure before this point leaves the fence signalled, so the slot can't hang.
        vkResetFences(device_, 1, &slot.fence);
        if (const VkResult result = vkQueueSubmit2(queue_, 1, &submit, slot.fence); result != VK_SUCCESS) {
            return vk_error("vkQueueSubmit2", result);
        }
        const VkPresentInfoKHR present{.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                                       .waitSemaphoreCount = 1,
                                       .pWaitSemaphores = &render_finished,
                                       .swapchainCount = 1,
                                       .pSwapchains = &sc.swapchain,
                                       .pImageIndices = &sc.image_index};
        const VkResult presented = vkQueuePresentKHR(queue_, &present);
        if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) {
            sc.dirty = true;
        } else if (presented != VK_SUCCESS) {
            return vk_error("vkQueuePresentKHR", presented);
        }
        return {};
    }
}  // namespace ge::rhi::vulkan
