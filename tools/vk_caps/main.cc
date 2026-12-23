// vk_caps: probe every Vulkan physical device for the features and limits the g_engine RHI requires.
// Exit code 0 when at least one device supports every requirement, 1 otherwise.

#include <volk.h>

#include <array>
#include <cstdio>
#include <string_view>
#include <vector>

#include "gengine/core/types.hh"

namespace {
    struct Check {
        std::string_view name;
        bool ok;
    };

    bool has_extension(const std::vector<VkExtensionProperties>& exts, std::string_view name) {
        for (const auto& e : exts) {
            if (name == e.extensionName) {
                return true;
            }
        }
        return false;
    }

    // Prints one device's report and returns whether it meets every requirement.
    bool report_device(VkPhysicalDevice device) {
        VkPhysicalDeviceVulkan13Features f13{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
        VkPhysicalDeviceVulkan12Features f12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
                                             .pNext = &f13};
        VkPhysicalDeviceFeatures2 features{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &f12};
        vkGetPhysicalDeviceFeatures2(device, &features);

        VkPhysicalDeviceVulkan12Properties p12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES};
        VkPhysicalDeviceDriverProperties driver{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES,
                                                .pNext = &p12};
        VkPhysicalDeviceProperties2 props{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &driver};
        vkGetPhysicalDeviceProperties2(device, &props);

        ge::u32 ext_count = 0;
        vkEnumerateDeviceExtensionProperties(device, nullptr, &ext_count, nullptr);
        std::vector<VkExtensionProperties> exts(ext_count);
        vkEnumerateDeviceExtensionProperties(device, nullptr, &ext_count, exts.data());

        const ge::u32 api = props.properties.apiVersion;
        std::printf("## %s\n\n", props.properties.deviceName);
        std::printf("- driver: %s %s\n", driver.driverName, driver.driverInfo);
        std::printf("- apiVersion: %u.%u.%u\n", VK_API_VERSION_MAJOR(api), VK_API_VERSION_MINOR(api),
                    VK_API_VERSION_PATCH(api));
        std::printf("- VK_KHR_portability_subset: %s\n",
                    has_extension(exts, "VK_KHR_portability_subset") ? "present" : "absent");

        const std::array<Check, 12> checks = {{
            {"apiVersion >= 1.3", api >= VK_API_VERSION_1_3},
            {"VK_KHR_swapchain", has_extension(exts, VK_KHR_SWAPCHAIN_EXTENSION_NAME)},
            {"dynamicRendering", f13.dynamicRendering == VK_TRUE},
            {"synchronization2", f13.synchronization2 == VK_TRUE},
            {"descriptorIndexing", f12.descriptorIndexing == VK_TRUE},
            {"runtimeDescriptorArray", f12.runtimeDescriptorArray == VK_TRUE},
            {"descriptorBindingPartiallyBound", f12.descriptorBindingPartiallyBound == VK_TRUE},
            {"descriptorBindingSampledImageUpdateAfterBind",
             f12.descriptorBindingSampledImageUpdateAfterBind == VK_TRUE},
            {"descriptorBindingStorageBufferUpdateAfterBind",
             f12.descriptorBindingStorageBufferUpdateAfterBind == VK_TRUE},
            {"descriptorBindingVariableDescriptorCount", f12.descriptorBindingVariableDescriptorCount == VK_TRUE},
            {"shaderSampledImageArrayNonUniformIndexing", f12.shaderSampledImageArrayNonUniformIndexing == VK_TRUE},
            {"shaderStorageBufferArrayNonUniformIndexing", f12.shaderStorageBufferArrayNonUniformIndexing == VK_TRUE},
        }};

        std::printf("\n| Requirement | Supported |\n|---|---|\n");
        bool all_ok = true;
        for (const auto& c : checks) {
            std::printf("| %.*s | %s |\n", static_cast<int>(c.name.size()), c.name.data(), c.ok ? "yes" : "**NO**");
            all_ok = all_ok && c.ok;
        }

        const auto& limits = props.properties.limits;
        std::printf("\n| Limit | Value |\n|---|---|\n");
        std::printf("| maxDescriptorSetUpdateAfterBindSampledImages | %u |\n",
                    p12.maxDescriptorSetUpdateAfterBindSampledImages);
        std::printf("| maxDescriptorSetUpdateAfterBindStorageBuffers | %u |\n",
                    p12.maxDescriptorSetUpdateAfterBindStorageBuffers);
        std::printf("| maxDescriptorSetUpdateAfterBindSamplers | %u |\n", p12.maxDescriptorSetUpdateAfterBindSamplers);
        std::printf("| maxPushConstantsSize | %u |\n", limits.maxPushConstantsSize);
        std::printf("\nResult: %s\n\n", all_ok ? "meets all requirements" : "MISSING requirements");
        return all_ok;
    }
}  // namespace

// Only std::vector allocation can throw here; terminating a CLI tool on allocation failure is acceptable.
int main() {  // NOLINT(bugprone-exception-escape)
    if (volkInitialize() != VK_SUCCESS) {
        std::fprintf(stderr, "vk_caps: Vulkan loader not found (install the LunarG Vulkan SDK)\n");
        return 1;
    }

    const std::array<const char*, 2> extensions = {VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME,
                                                   VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME};
    const VkApplicationInfo app{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "vk_caps", .apiVersion = VK_API_VERSION_1_3};
    const VkInstanceCreateInfo info{.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                    .flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR,
                                    .pApplicationInfo = &app,
                                    .enabledExtensionCount = static_cast<ge::u32>(extensions.size()),
                                    .ppEnabledExtensionNames = extensions.data()};
    VkInstance instance = VK_NULL_HANDLE;
    if (vkCreateInstance(&info, nullptr, &instance) != VK_SUCCESS) {
        std::fprintf(stderr, "vk_caps: vkCreateInstance failed\n");
        return 1;
    }
    volkLoadInstanceOnly(instance);

    const ge::u32 loader = volkGetInstanceVersion();
    std::printf("# Vulkan capability report\n\nLoader version: %u.%u.%u\n\n", VK_API_VERSION_MAJOR(loader),
                VK_API_VERSION_MINOR(loader), VK_API_VERSION_PATCH(loader));

    ge::u32 count = 0;
    vkEnumeratePhysicalDevices(instance, &count, nullptr);
    std::vector<VkPhysicalDevice> devices(count);
    vkEnumeratePhysicalDevices(instance, &count, devices.data());

    bool any_ok = false;
    for (VkPhysicalDevice d : devices) {
        any_ok = report_device(d) || any_ok;
    }
    vkDestroyInstance(instance, nullptr);
    return any_ok ? 0 : 1;
}
