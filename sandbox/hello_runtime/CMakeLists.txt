add_executable(hello_runtime main.cc)
target_link_libraries(hello_runtime PRIVATE gengine::runtime)
ge_target_options(hello_runtime)
