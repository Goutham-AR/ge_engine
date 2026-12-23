# Prints the Vulkan capabilities g_engine relies on and exits non-zero if a requirement is missing.
add_executable(vk_caps main.cc)
target_link_libraries(vk_caps PRIVATE gengine::core volk::volk)
ge_target_options(vk_caps)
