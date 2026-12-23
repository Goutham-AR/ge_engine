#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <span>

#include "../src/vk_device.hh"
#include "gengine/rhi/command_list.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"

// GPU tests (label "gpu"). GE_TEST_SHADER_DIR holds test_triangle.{vert,frag}.spv, built by ge_add_shaders.
namespace {
    struct ValidationGuard {
        ge::u32 before = ge::rhi::vulkan::process_validation_error_count();
        ~ValidationGuard() { CHECK(ge::rhi::vulkan::process_validation_error_count() == before); }
    };

    std::unique_ptr<ge::rhi::Device> make_device() {
        auto device = ge::rhi::vulkan::create_device({.enable_validation = true});
        REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
        return std::move(*device);
    }

    std::filesystem::path shader_dir() { return GE_TEST_SHADER_DIR; }

    ge::rhi::PipelineDesc triangle_desc() {
        return {.vertex_spirv = shader_dir() / "test_triangle.vert.spv",
                .fragment_spirv = shader_dir() / "test_triangle.frag.spv",
                .color_format = ge::rhi::Format::RGBA8Unorm,
                .cull = ge::rhi::CullMode::None,
                .debug_name = "test triangle"};
    }

    struct Vertex {
        ge::Vec4 position;
        ge::Vec4 color;
    };

    // Writes `bytes` to a fresh file in the temp directory and returns its path.
    std::filesystem::path write_temp(const char* name, std::span<const char> bytes) {
        const auto path = std::filesystem::temp_directory_path() / name;
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        return path;
    }
}  // namespace

TEST_CASE("pipeline from compiled Slang shaders is created") {
    const ValidationGuard guard;
    auto device = make_device();

    auto pipeline = device->create_graphics_pipeline(triangle_desc());
    REQUIRE_MESSAGE(pipeline.has_value(), (pipeline ? "" : pipeline.error().message));

    // Draw with it offscreen so binding, push constants and vertex pulling are validated too.
    const std::array<Vertex, 3> vertices{{{{0.0f, -0.5f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f, 1.0f}},
                                          {{0.5f, 0.5f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f, 1.0f}},
                                          {{-0.5f, 0.5f, 0.0f, 1.0f}, {0.0f, 0.0f, 1.0f, 1.0f}}}};
    auto buffer = device->create_buffer({.size = sizeof(vertices), .debug_name = "test triangle vertices"});
    REQUIRE(buffer.has_value());
    REQUIRE(device->upload_buffer(*buffer, std::as_bytes(std::span{vertices})).has_value());
    auto target = device->create_texture({.width = 64,
                                          .height = 64,
                                          .format = ge::rhi::Format::RGBA8Unorm,
                                          .usage = ge::rhi::TextureUsage::ColorAttachment,
                                          .debug_name = "test triangle target"});
    REQUIRE(target.has_value());

    const ge::u32 vertex_buffer = device->bindless_index(*buffer);
    auto submitted = device->submit_immediate([&](ge::rhi::CommandList& cmd) {
        cmd.texture_barrier(*target, ge::rhi::TextureState::Undefined, ge::rhi::TextureState::ColorAttachment);
        cmd.begin_rendering({.color = {.texture = *target}, .width = 64, .height = 64});
        cmd.bind_pipeline(*pipeline);
        cmd.push_constants(std::as_bytes(std::span{&vertex_buffer, 1}));
        cmd.draw(3);
        cmd.end_rendering();
    });
    REQUIRE(submitted.has_value());

    CHECK(device->destroy(*pipeline));
    CHECK_FALSE(device->destroy(*pipeline));  // stale after the first destroy
    CHECK(device->destroy(*buffer));
    CHECK(device->destroy(*target));
    device->wait_idle();
    CHECK(device->validation_error_count() == 0);
}

TEST_CASE("missing SPIR-V file returns IoError") {
    const ValidationGuard guard;
    auto device = make_device();
    auto desc = triangle_desc();
    desc.fragment_spirv = shader_dir() / "does_not_exist.frag.spv";

    auto pipeline = device->create_graphics_pipeline(desc);
    REQUIRE_FALSE(pipeline.has_value());
    CHECK(pipeline.error().code == ge::ErrorCode::IoError);
    CHECK(pipeline.error().message.find("does_not_exist.frag.spv") != std::string::npos);
    CHECK(device->validation_error_count() == 0);
}

TEST_CASE("non-SPIR-V file returns InvalidArgument") {
    const ValidationGuard guard;
    auto device = make_device();

    SUBCASE("8 bytes without the SPIR-V magic number") {
        const std::array<char, 8> garbage{'g', 'a', 'r', 'b', 'a', 'g', 'e', '!'};
        auto desc = triangle_desc();
        desc.vertex_spirv = write_temp("ge_test_garbage.spv", garbage);
        auto pipeline = device->create_graphics_pipeline(desc);
        REQUIRE_FALSE(pipeline.has_value());
        CHECK(pipeline.error().code == ge::ErrorCode::InvalidArgument);
    }
    SUBCASE("size not a multiple of 4") {
        const std::array<char, 6> truncated{'\x03', '\x02', '\x23', '\x07', '\0', '\0'};  // magic, then 2 bytes
        auto desc = triangle_desc();
        desc.vertex_spirv = write_temp("ge_test_truncated.spv", truncated);
        auto pipeline = device->create_graphics_pipeline(desc);
        REQUIRE_FALSE(pipeline.has_value());
        CHECK(pipeline.error().code == ge::ErrorCode::InvalidArgument);
    }
    CHECK(device->validation_error_count() == 0);
}
