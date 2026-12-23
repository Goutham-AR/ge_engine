add_executable(hello_clear main.cc)
target_link_libraries(hello_clear PRIVATE gengine::runtime gengine::rhi_vulkan)
ge_target_options(hello_clear)
