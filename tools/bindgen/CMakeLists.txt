# Writes the TypeScript declarations of the components that scripts can use.
add_executable(bindgen main.cc)
target_link_libraries(bindgen PRIVATE gengine::runtime)
ge_target_options(bindgen)
ge_export_engine(bindgen)  # game modules add components
