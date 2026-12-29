#include "vk_device.hh"

#include "vk_command_list.hh"

#include <dlfcn.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "gengine/core/assert.hh"
#include "gengine/core/log.hh"
#include "gengine/core/profile.hh"
#include "gengine/rhi_vulkan/requirements.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"

namespace ge::rhi::vulkan {
    namespace {
        constexpr const char* kValidationLayer = "VK_LAYER_KHRONOS_validation";
        constexpr const char* kPortabilitySubset = "VK_KHR_portability_subset";  // beta header name, spelled out

        std::unexpected<Error> vk_error(std::string_view what, VkResult result) {
            return make_error(ErrorCode::PlatformError, "{} failed (VkResult {})", what, static_cast<int>(result));
        }

        bool has_extension(const std::vector<VkExtensionProperties>& extensions, std::string_view name) {
            return std::ranges::any_of(extensions, [&](const auto& e) { return name == e.extensionName; });
        }

        std::vector<VkExtensionProperties> device_extensions(VkPhysicalDevice device) {
            u32 count = 0;
            vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr);
            std::vector<VkExtensionProperties> extensions(count);
            vkEnumerateDeviceExtensionProperties(device, nullptr, &count, extensions.data());
            return extensions;
        }

        DeviceFeatures query_features(VkPhysicalDevice device) {
            VkPhysicalDeviceProperties props{};
            vkGetPhysicalDeviceProperties(device, &props);
            DeviceFeatures out{
                .api_1_3 = props.apiVersion >= VK_API_VERSION_1_3,
                .has_swapchain_extension = has_extension(device_extensions(device), VK_KHR_SWAPCHAIN_EXTENSION_NAME)};
            if (!out.api_1_3) {
                return out;  // 1.2/1.3 feature structs may only be chained on devices that support them.
            }
            VkPhysicalDeviceVulkan13Features f13{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
            VkPhysicalDeviceVulkan12Features f12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
                                                 .pNext = &f13};
            VkPhysicalDeviceVulkan11Features f11{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
                                                 .pNext = &f12};
            VkPhysicalDeviceFeatures2 features{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f11};
            vkGetPhysicalDeviceFeatures2(device, &features);
            out.dynamic_rendering = f13.dynamicRendering == VK_TRUE;
            out.synchronization2 = f13.synchronization2 == VK_TRUE;
            out.descriptor_indexing = f12.descriptorIndexing == VK_TRUE;
            out.runtime_descriptor_array = f12.runtimeDescriptorArray == VK_TRUE;
            out.descriptor_binding_partially_bound = f12.descriptorBindingPartiallyBound == VK_TRUE;
            out.sampled_image_update_after_bind = f12.descriptorBindingSampledImageUpdateAfterBind == VK_TRUE;
            out.storage_buffer_update_after_bind = f12.descriptorBindingStorageBufferUpdateAfterBind == VK_TRUE;
            out.variable_descriptor_count = f12.descriptorBindingVariableDescriptorCount == VK_TRUE;
            out.sampled_image_array_non_uniform_indexing = f12.shaderSampledImageArrayNonUniformIndexing == VK_TRUE;
            out.storage_buffer_array_non_uniform_indexing = f12.shaderStorageBufferArrayNonUniformIndexing == VK_TRUE;
            out.shader_draw_parameters = f11.shaderDrawParameters == VK_TRUE;
            return out;
        }

        // Makes volk call the driver itself. The library stays loaded: volk keeps pointers into it.
        Result<void> load_driver(const std::filesystem::path& path) {
            void* library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
            if (library == nullptr) {
                return make_error(ErrorCode::Unsupported, "cannot load the Vulkan driver: {}", dlerror());
            }
            void* entry = dlsym(library, "vkGetInstanceProcAddr");
            if (entry == nullptr) {
                return make_error(ErrorCode::Unsupported, "{} is not a Vulkan driver", path.string());
            }
            volkInitializeCustom(reinterpret_cast<PFN_vkGetInstanceProcAddr>(entry));
            return {};
        }

        std::atomic<u32> g_process_validation_errors{0};
    }  // namespace

    u32 process_validation_error_count() { return g_process_validation_errors.load(); }

    Result<std::unique_ptr<Device>> create_device(const DeviceDesc& desc, const std::filesystem::path& driver) {
        auto device = VulkanDevice::create(desc, driver);
        if (!device) {
            return std::unexpected(device.error());
        }
        return std::unique_ptr<Device>(std::move(*device));
    }

    Result<std::unique_ptr<VulkanDevice>> VulkanDevice::create(const DeviceDesc& desc,
                                                               const std::filesystem::path& driver) {
        if (!driver.empty()) {
            if (auto r = load_driver(driver); !r) {
                return std::unexpected(r.error());
            }
        } else if (const VkResult result = volkInitialize(); result != VK_SUCCESS) {
            return make_error(ErrorCode::Unsupported, "Vulkan loader not found (install the LunarG Vulkan SDK)");
        }
        std::unique_ptr<VulkanDevice> device(new VulkanDevice());
        if (auto r = device->create_instance(desc.enable_validation); !r) {
            return std::unexpected(r.error());
        }
        if (desc.surface.has_value()) {
            if (auto r = device->create_surface(*desc.surface); !r) {
                return std::unexpected(r.error());
            }
            device->swapchain_->vsync = desc.vsync;
        }
        if (auto r = device->pick_physical_device(); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = device->create_logical_device(); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = device->create_allocator(); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = device->create_bindless_layout(); !r) {
            return std::unexpected(r.error());
        }
        if (auto r = device->create_immediate_context(); !r) {
            return std::unexpected(r.error());
        }
        if (device->swapchain_) {
            if (auto r = device->create_frame_slots(); !r) {
                return std::unexpected(r.error());
            }
            if (auto r = device->recreate_swapchain(desc.width, desc.height); !r) {
                return std::unexpected(r.error());
            }
        }
        return device;
    }

    // Only allocation failure (logging, free-list growth) can throw here; terminating on OOM at shutdown is fine.
    VulkanDevice::~VulkanDevice() {  // NOLINT(bugprone-exception-escape)
        if (device_ != VK_NULL_HANDLE) {
            vkDeviceWaitIdle(device_);
            destroy_swapchain();  // its images are in the texture pool but not device-owned
            release_live_resources();
            deletion_queue_.flush();
            vkDestroyFence(device_, immediate_fence_, nullptr);
            vkDestroyCommandPool(device_, immediate_pool_, nullptr);
            vkDestroyPipelineLayout(device_, pipeline_layout_, nullptr);
            vkDestroyDescriptorPool(device_, bindless_pool_, nullptr);
            vkDestroyDescriptorSetLayout(device_, bindless_layout_, nullptr);
            if (allocator_ != VK_NULL_HANDLE) {
                vmaDestroyAllocator(allocator_);
            }
            vkDestroyDevice(device_, nullptr);
        }
        if (instance_ != VK_NULL_HANDLE) {
            if (swapchain_ && swapchain_->surface != VK_NULL_HANDLE) {
                vkDestroySurfaceKHR(instance_, swapchain_->surface, nullptr);
            }
            if (messenger_ != VK_NULL_HANDLE) {
                vkDestroyDebugUtilsMessengerEXT(instance_, messenger_, nullptr);
            }
            vkDestroyInstance(instance_, nullptr);
        }
    }

    VKAPI_ATTR VkBool32 VKAPI_CALL VulkanDevice::debug_callback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                                                VkDebugUtilsMessageTypeFlagsEXT types,
                                                                const VkDebugUtilsMessengerCallbackDataEXT* data,
                                                                void* user_data) {
        auto* self = static_cast<VulkanDevice*>(user_data);
        const char* message = data != nullptr && data->pMessage != nullptr ? data->pMessage : "(no message)";
        if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0) {
            self->validation_errors_.fetch_add(1);
            g_process_validation_errors.fetch_add(1);
            Log::error("[vulkan] {}", message);
        } else if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) != 0) {
            // GENERAL-only warnings are loader housekeeping (e.g. duplicate layer manifests): trace level.
            if (types == VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT) {
                Log::trace("[vulkan] {}", message);
            } else {
                Log::warn("[vulkan] {}", message);
            }
        }
        return VK_FALSE;
    }

    Result<void> VulkanDevice::create_instance(bool enable_validation) {
        u32 count = 0;
        vkEnumerateInstanceExtensionProperties(nullptr, &count, nullptr);
        std::vector<VkExtensionProperties> available(count);
        vkEnumerateInstanceExtensionProperties(nullptr, &count, available.data());

        std::vector<const char*> extensions = {VK_KHR_SURFACE_EXTENSION_NAME, VK_EXT_METAL_SURFACE_EXTENSION_NAME};
        // The loader hides MoltenVK without this extension. A driver that is used directly does not have it.
        const bool enumerate_portability = has_extension(available, VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        if (enumerate_portability) {
            extensions.push_back(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME);
        }
        if (enable_validation) {
            extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }
        for (const char* name : extensions) {
            if (!has_extension(available, name)) {
                return make_error(ErrorCode::Unsupported, "Vulkan instance extension {} is not available", name);
            }
        }

        std::vector<const char*> layers;
        if (enable_validation) {
            vkEnumerateInstanceLayerProperties(&count, nullptr);
            std::vector<VkLayerProperties> available_layers(count);
            vkEnumerateInstanceLayerProperties(&count, available_layers.data());
            const bool found = std::ranges::any_of(
                available_layers, [](const auto& l) { return std::string_view(l.layerName) == kValidationLayer; });
            if (!found) {
                return make_error(ErrorCode::Unsupported,
                                  "{} not found: install the LunarG Vulkan SDK or disable validation",
                                  kValidationLayer);
            }
            layers.push_back(kValidationLayer);
        }

        // Synchronization validation is opt-in in the layer; without it missing barriers pass core validation.
        const VkBool32 validate_sync = VK_TRUE;
        const VkLayerSettingEXT layer_setting{.pLayerName = kValidationLayer,
                                              .pSettingName = "validate_sync",
                                              .type = VK_LAYER_SETTING_TYPE_BOOL32_EXT,
                                              .valueCount = 1,
                                              .pValues = &validate_sync};
        const VkLayerSettingsCreateInfoEXT layer_settings{
            .sType = VK_STRUCTURE_TYPE_LAYER_SETTINGS_CREATE_INFO_EXT, .settingCount = 1, .pSettings = &layer_setting};
        const VkDebugUtilsMessengerCreateInfoEXT messenger_info{
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
            .pNext = &layer_settings,
            .messageSeverity =
                VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
            .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
            .pfnUserCallback = &VulkanDevice::debug_callback,
            .pUserData = this,
        };
        const VkApplicationInfo app{.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                                    .pApplicationName = "g_engine",
                                    .pEngineName = "g_engine",
                                    .apiVersion = VK_API_VERSION_1_3};
        const VkInstanceCreateInfo info{
            .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
            .pNext = enable_validation ? &messenger_info : nullptr,  // also catches create/destroy-instance errors
            .flags = enumerate_portability ? VkInstanceCreateFlags{VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR}
                                           : VkInstanceCreateFlags{0},
            .pApplicationInfo = &app,
            .enabledLayerCount = static_cast<u32>(layers.size()),
            .ppEnabledLayerNames = layers.data(),
            .enabledExtensionCount = static_cast<u32>(extensions.size()),
            .ppEnabledExtensionNames = extensions.data(),
        };
        if (const VkResult result = vkCreateInstance(&info, nullptr, &instance_); result != VK_SUCCESS) {
            return vk_error("vkCreateInstance", result);
        }
        volkLoadInstance(instance_);

        if (enable_validation) {
            if (const VkResult result =
                    vkCreateDebugUtilsMessengerEXT(instance_, &messenger_info, nullptr, &messenger_);
                result != VK_SUCCESS) {
                return vk_error("vkCreateDebugUtilsMessengerEXT", result);
            }
        }
        return {};
    }

    Result<void> VulkanDevice::pick_physical_device() {
        u32 count = 0;
        vkEnumeratePhysicalDevices(instance_, &count, nullptr);
        std::vector<VkPhysicalDevice> devices(count);
        vkEnumeratePhysicalDevices(instance_, &count, devices.data());
        if (devices.empty()) {
            return make_error(ErrorCode::Unsupported, "No Vulkan physical device found");
        }

        VkPhysicalDevice fallback = VK_NULL_HANDLE;
        std::string rejected;
        for (VkPhysicalDevice candidate : devices) {
            VkPhysicalDeviceDriverProperties driver{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
            VkPhysicalDeviceProperties2 props{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
                                              .pNext = &driver};
            vkGetPhysicalDeviceProperties2(candidate, &props);

            const auto missing = missing_requirements(query_features(candidate));
            if (!missing.empty()) {
                rejected += std::string(props.properties.deviceName) + " (" + driver.driverName + ") lacks";
                for (const auto& name : missing) {
                    rejected += " " + name;
                }
                rejected += "; ";
                continue;
            }
            if (driver.driverID == VK_DRIVER_ID_MOLTENVK) {
                physical_device_ = candidate;  // the spec's chosen driver wins when several qualify
                break;
            }
            if (fallback == VK_NULL_HANDLE) {
                fallback = candidate;
            }
        }
        if (physical_device_ == VK_NULL_HANDLE) {
            physical_device_ = fallback;
        }
        if (physical_device_ == VK_NULL_HANDLE) {
            return make_error(ErrorCode::Unsupported, "No Vulkan device meets the engine requirements: {}", rejected);
        }

        VkPhysicalDeviceDriverProperties driver{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
        VkPhysicalDeviceVulkan12Properties p12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES,
                                               .pNext = &driver};
        VkPhysicalDeviceVulkan11Properties p11{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_PROPERTIES,
                                               .pNext = &p12};
        VkPhysicalDeviceProperties2 props{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &p11};
        vkGetPhysicalDeviceProperties2(physical_device_, &props);
        // Each binding is capped by its update-after-bind limit; create_bindless_layout then fits the whole set to
        // maxPerSetDescriptors (MoltenVK: 1212), which the update-after-bind limits alone do not reveal.
        bindless_counts_ = {
            .textures = std::min(kMaxBindlessTextures, p12.maxDescriptorSetUpdateAfterBindSampledImages),
            .buffers = std::min(kMaxBindlessBuffers, p12.maxDescriptorSetUpdateAfterBindStorageBuffers),
            .samplers = std::min(kMaxBindlessSamplers, p12.maxDescriptorSetUpdateAfterBindSamplers)};
        max_per_set_descriptors_ = p11.maxPerSetDescriptors;
        has_portability_subset_ = has_extension(device_extensions(physical_device_), kPortabilitySubset);
        Log::info("Vulkan device: {} ({} {})", props.properties.deviceName, driver.driverName, driver.driverInfo);
        return {};
    }

    Result<void> VulkanDevice::create_logical_device() {
        u32 count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(physical_device_, &count, nullptr);
        std::vector<VkQueueFamilyProperties> families(count);
        vkGetPhysicalDeviceQueueFamilyProperties(physical_device_, &count, families.data());
        const VkSurfaceKHR surface = swapchain_ ? swapchain_->surface : VK_NULL_HANDLE;
        const auto supports = [&](u32 family) {
            if ((families[family].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0) {
                return false;
            }
            VkBool32 present = VK_TRUE;
            if (surface != VK_NULL_HANDLE) {
                vkGetPhysicalDeviceSurfaceSupportKHR(physical_device_, family, surface, &present);
            }
            return present == VK_TRUE;
        };
        u32 chosen = 0;
        while (chosen < count && !supports(chosen)) {
            ++chosen;
        }
        const auto graphics = families.begin() + chosen;
        if (graphics == families.end()) {
            return make_error(ErrorCode::Unsupported,
                              "Vulkan device has no graphics queue that can present to the surface");
        }
        queue_family_ = static_cast<u32>(graphics - families.begin());

        const float priority = 1.0f;
        const VkDeviceQueueCreateInfo queue_info{.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                                 .queueFamilyIndex = queue_family_,
                                                 .queueCount = 1,
                                                 .pQueuePriorities = &priority};

        std::vector<const char*> extensions = {VK_KHR_SWAPCHAIN_EXTENSION_NAME};
        if (has_portability_subset_) {
            extensions.push_back(kPortabilitySubset);  // mandatory when the driver exposes it (MoltenVK)
        }

        VkPhysicalDeviceVulkan13Features f13{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
                                             .synchronization2 = VK_TRUE,
                                             .dynamicRendering = VK_TRUE};
        VkPhysicalDeviceVulkan12Features f12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
                                             .pNext = &f13,
                                             .descriptorIndexing = VK_TRUE,
                                             .shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
                                             .shaderStorageBufferArrayNonUniformIndexing = VK_TRUE,
                                             .descriptorBindingSampledImageUpdateAfterBind = VK_TRUE,
                                             .descriptorBindingStorageBufferUpdateAfterBind = VK_TRUE,
                                             .descriptorBindingPartiallyBound = VK_TRUE,
                                             .descriptorBindingVariableDescriptorCount = VK_TRUE,
                                             .runtimeDescriptorArray = VK_TRUE};
        VkPhysicalDeviceVulkan11Features f11{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
                                             .pNext = &f12,
                                             .shaderDrawParameters = VK_TRUE};
        const VkPhysicalDeviceFeatures2 features{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f11};
        const VkDeviceCreateInfo info{.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                                      .pNext = &features,
                                      .queueCreateInfoCount = 1,
                                      .pQueueCreateInfos = &queue_info,
                                      .enabledExtensionCount = static_cast<u32>(extensions.size()),
                                      .ppEnabledExtensionNames = extensions.data()};
        if (const VkResult result = vkCreateDevice(physical_device_, &info, nullptr, &device_); result != VK_SUCCESS) {
            return vk_error("vkCreateDevice", result);
        }
        volkLoadDevice(device_);
        vkGetDeviceQueue(device_, queue_family_, 0, &queue_);
        return {};
    }

    Result<void> VulkanDevice::create_allocator() {
        const VmaVulkanFunctions functions{.vkGetInstanceProcAddr = vkGetInstanceProcAddr,
                                           .vkGetDeviceProcAddr = vkGetDeviceProcAddr};
        const VmaAllocatorCreateInfo info{.physicalDevice = physical_device_,
                                          .device = device_,
                                          .pVulkanFunctions = &functions,
                                          .instance = instance_,
                                          .vulkanApiVersion = VK_API_VERSION_1_3};
        if (const VkResult result = vmaCreateAllocator(&info, &allocator_); result != VK_SUCCESS) {
            return vk_error("vmaCreateAllocator", result);
        }
        return {};
    }

    Result<void> VulkanDevice::create_bindless_layout() {
        constexpr VkDescriptorBindingFlags kFlags =
            VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT;
        const std::array<VkDescriptorBindingFlags, 3> binding_flags = {kFlags, kFlags, kFlags};
        const VkDescriptorSetLayoutBindingFlagsCreateInfo flags_info{
            .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
            .bindingCount = static_cast<u32>(binding_flags.size()),
            .pBindingFlags = binding_flags.data()};

        // maxPerSetDescriptors is only a guide: the driver's own answer decides. Try the full budget, then one
        // less (MoltenVK reserves a slot: it accepts 1211 of its advertised 1212), then shrink by halves.
        const BindlessCounts desired = bindless_counts_;
        u32 budget = max_per_set_descriptors_;
        bool supported = false;
        std::array<VkDescriptorSetLayoutBinding, 3> bindings{};
        VkDescriptorSetLayoutCreateInfo layout_info{};
        for (int attempt = 0; attempt < 8 && !supported; ++attempt) {
            bindless_counts_ = fit_bindless_counts(desired, budget);
            bindings = {
                VkDescriptorSetLayoutBinding{.binding = kBindingTextures,
                                             .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                                             .descriptorCount = bindless_counts_.textures,
                                             .stageFlags = VK_SHADER_STAGE_ALL},
                VkDescriptorSetLayoutBinding{.binding = kBindingSamplers,
                                             .descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER,
                                             .descriptorCount = bindless_counts_.samplers,
                                             .stageFlags = VK_SHADER_STAGE_ALL},
                VkDescriptorSetLayoutBinding{.binding = kBindingBuffers,
                                             .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                             .descriptorCount = bindless_counts_.buffers,
                                             .stageFlags = VK_SHADER_STAGE_ALL},
            };
            layout_info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                           .pNext = &flags_info,
                           .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
                           .bindingCount = static_cast<u32>(bindings.size()),
                           .pBindings = bindings.data()};
            VkDescriptorSetLayoutSupport support{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_SUPPORT};
            vkGetDescriptorSetLayoutSupport(device_, &layout_info, &support);
            supported = support.supported == VK_TRUE;
            budget = attempt == 0 ? budget - 1 : budget / 2;
        }
        if (!supported) {
            return make_error(ErrorCode::Unsupported, "No bindless descriptor layout size is supported by this device");
        }
        Log::info("Bindless set: {} textures, {} buffers, {} samplers", bindless_counts_.textures,
                  bindless_counts_.buffers, bindless_counts_.samplers);
        texture_slots_ = BindlessSlots(bindless_counts_.textures);
        buffer_slots_ = BindlessSlots(bindless_counts_.buffers);
        sampler_slots_ = BindlessSlots(bindless_counts_.samplers);
        if (const VkResult result = vkCreateDescriptorSetLayout(device_, &layout_info, nullptr, &bindless_layout_);
            result != VK_SUCCESS) {
            return vk_error("vkCreateDescriptorSetLayout", result);
        }

        const std::array pool_sizes = {
            VkDescriptorPoolSize{.type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                                 .descriptorCount = bindless_counts_.textures},
            VkDescriptorPoolSize{.type = VK_DESCRIPTOR_TYPE_SAMPLER, .descriptorCount = bindless_counts_.samplers},
            VkDescriptorPoolSize{.type = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
                                 .descriptorCount = bindless_counts_.buffers},
        };
        const VkDescriptorPoolCreateInfo pool_info{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                                   .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT,
                                                   .maxSets = 1,
                                                   .poolSizeCount = static_cast<u32>(pool_sizes.size()),
                                                   .pPoolSizes = pool_sizes.data()};
        if (const VkResult result = vkCreateDescriptorPool(device_, &pool_info, nullptr, &bindless_pool_);
            result != VK_SUCCESS) {
            return vk_error("vkCreateDescriptorPool", result);
        }

        const VkDescriptorSetAllocateInfo alloc_info{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                                     .descriptorPool = bindless_pool_,
                                                     .descriptorSetCount = 1,
                                                     .pSetLayouts = &bindless_layout_};
        if (const VkResult result = vkAllocateDescriptorSets(device_, &alloc_info, &bindless_set_);
            result != VK_SUCCESS) {
            return vk_error("vkAllocateDescriptorSets", result);
        }

        const VkPushConstantRange push_range{
            .stageFlags = VK_SHADER_STAGE_ALL, .offset = 0, .size = kMaxPushConstantBytes};
        const VkPipelineLayoutCreateInfo pipeline_layout_info{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                                                              .setLayoutCount = 1,
                                                              .pSetLayouts = &bindless_layout_,
                                                              .pushConstantRangeCount = 1,
                                                              .pPushConstantRanges = &push_range};
        if (const VkResult result = vkCreatePipelineLayout(device_, &pipeline_layout_info, nullptr, &pipeline_layout_);
            result != VK_SUCCESS) {
            return vk_error("vkCreatePipelineLayout", result);
        }
        return {};
    }

    // Resources the caller never destroyed: report and destroy them (the GPU is idle) so VMA's leak assert never
    // fires and nothing reaches vkDestroyDevice alive.
    void VulkanDevice::release_live_resources() {
        if (const u32 live = buffers_.size() + textures_.size() + samplers_.size() + pipelines_.size(); live > 0) {
            try {  // runs from the destructor: a failed log (bad_alloc while formatting) must not escape it
                Log::warn(
                    "Vulkan device destroyed with {} live resources ({} buffers, {} textures, {} samplers, {} "
                    "pipelines)",
                    live, buffers_.size(), textures_.size(), samplers_.size(), pipelines_.size());
            } catch (...) {  // NOLINT(bugprone-empty-catch): nothing useful to do if logging itself fails
            }
        }
        buffers_.drain([&](VulkanBuffer&& b) { vmaDestroyBuffer(allocator_, b.buffer, b.allocation); });
        textures_.drain([&](VulkanTexture&& t) {
            vkDestroyImageView(device_, t.view, nullptr);
            if (t.allocation != VK_NULL_HANDLE) {
                vmaDestroyImage(allocator_, t.image, t.allocation);
            }
        });
        samplers_.drain([&](VulkanSampler&& s) { vkDestroySampler(device_, s.sampler, nullptr); });
        pipelines_.drain([&](VulkanPipeline&& p) { vkDestroyPipeline(device_, p.pipeline, nullptr); });
    }

    Result<void> VulkanDevice::create_immediate_context() {
        const VkCommandPoolCreateInfo pool_info{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                                .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT,
                                                .queueFamilyIndex = queue_family_};
        if (const VkResult result = vkCreateCommandPool(device_, &pool_info, nullptr, &immediate_pool_);
            result != VK_SUCCESS) {
            return vk_error("vkCreateCommandPool", result);
        }
        const VkCommandBufferAllocateInfo alloc{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                                .commandPool = immediate_pool_,
                                                .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                                                .commandBufferCount = 1};
        if (const VkResult result = vkAllocateCommandBuffers(device_, &alloc, &immediate_cmd_); result != VK_SUCCESS) {
            return vk_error("vkAllocateCommandBuffers", result);
        }
        const VkFenceCreateInfo fence_info{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        if (const VkResult result = vkCreateFence(device_, &fence_info, nullptr, &immediate_fence_);
            result != VK_SUCCESS) {
            return vk_error("vkCreateFence", result);
        }
        return {};
    }

    // Records, submits and waits. Blocking by design: uploads and tests, never per-frame work.
    Result<void> VulkanDevice::submit_immediate(const std::function<void(CommandList&)>& record) {
        GE_PROFILE_ZONE("rhi::submit_immediate");
        // One shared command buffer: a nested call (e.g. upload_buffer inside `record`) would reset it mid-recording.
        GE_ASSERT(!in_immediate_, "submit_immediate: nested call (no Device resource calls inside `record`)");
        if (const VkResult result = vkResetCommandPool(device_, immediate_pool_, 0); result != VK_SUCCESS) {
            return vk_error("vkResetCommandPool", result);
        }
        const VkCommandBufferBeginInfo begin{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                             .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
        if (const VkResult result = vkBeginCommandBuffer(immediate_cmd_, &begin); result != VK_SUCCESS) {
            return vk_error("vkBeginCommandBuffer", result);
        }
        // Submissions are not memory-ordered against each other: wait for earlier work (e.g. an in-flight frame still
        // reading a buffer this upload overwrites) before anything recorded here runs.
        const VkMemoryBarrier2 ordering{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                                        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                        .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
                                        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                                        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
        const VkDependencyInfo ordering_dependency{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &ordering};
        vkCmdPipelineBarrier2(immediate_cmd_, &ordering_dependency);
        // The bindless set is bound up front so recorded draws/dispatches can index it.
        vkCmdBindDescriptorSets(immediate_cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_layout_, 0, 1, &bindless_set_,
                                0, nullptr);
        VulkanCommandList list(*this, immediate_cmd_);
        in_immediate_ = true;
        record(list);
        in_immediate_ = false;
        // A fence makes device writes available but not host-visible: this barrier lets the caller read mapped
        // memory (readbacks) and later submissions see everything written here.
        const VkMemoryBarrier2 visibility{
            .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
            .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
            .dstStageMask = VK_PIPELINE_STAGE_2_HOST_BIT | VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
            .dstAccessMask = VK_ACCESS_2_HOST_READ_BIT | VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT};
        const VkDependencyInfo dependency{
            .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &visibility};
        vkCmdPipelineBarrier2(immediate_cmd_, &dependency);
        if (const VkResult result = vkEndCommandBuffer(immediate_cmd_); result != VK_SUCCESS) {
            return vk_error("vkEndCommandBuffer", result);
        }
        const VkCommandBufferSubmitInfo cmd_info{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
                                                 .commandBuffer = immediate_cmd_};
        const VkSubmitInfo2 submit{
            .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2, .commandBufferInfoCount = 1, .pCommandBufferInfos = &cmd_info};
        if (const VkResult result = vkQueueSubmit2(queue_, 1, &submit, immediate_fence_); result != VK_SUCCESS) {
            return vk_error("vkQueueSubmit2", result);
        }
        if (const VkResult result = vkWaitForFences(device_, 1, &immediate_fence_, VK_TRUE, UINT64_MAX);
            result != VK_SUCCESS) {
            return vk_error("vkWaitForFences", result);
        }
        vkResetFences(device_, 1, &immediate_fence_);
        return {};
    }

    void VulkanDevice::wait_idle() {
        vkDeviceWaitIdle(device_);
        // With a frame open, its not-yet-submitted commands may still reference resources destroyed this frame.
        if (!frame_list_) {
            deletion_queue_.collect(frame_index_);
        } else if (frame_index_ > 0) {
            deletion_queue_.collect(frame_index_ - 1);
        }
    }
}  // namespace ge::rhi::vulkan
