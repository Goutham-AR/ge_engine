#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstring>
#include <vector>

#include "../src/vk_device.hh"
#include "gengine/platform/window.hh"
#include "gengine/rhi/command_list.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"

// GPU tests (label "gpu"): need MoltenVK and the validation layer.
// Every test scopes its device and checks the process-wide counter afterwards, so errors raised during destruction
// (leaked or half-destroyed objects) fail the test too.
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
}  // namespace

TEST_CASE("buffer upload round-trips through a readback buffer") {
    const ValidationGuard guard;
    auto device = make_device();
    std::array<std::byte, 256> data{};
    for (std::size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<std::byte>(i);
    }

    auto gpu = device->create_buffer({.size = data.size(),
                                      .usage = ge::rhi::BufferUsage::Storage | ge::rhi::BufferUsage::TransferSrc,
                                      .memory = ge::rhi::MemoryUsage::GpuOnly,
                                      .debug_name = "test gpu buffer"});
    REQUIRE(gpu.has_value());
    auto readback = device->create_buffer({.size = data.size(),
                                           .usage = ge::rhi::BufferUsage::TransferDst,
                                           .memory = ge::rhi::MemoryUsage::GpuToCpu,
                                           .debug_name = "test readback"});
    REQUIRE(readback.has_value());

    REQUIRE(device->upload_buffer(*gpu, data).has_value());
    REQUIRE(device->submit_immediate([&](ge::rhi::CommandList& cmd) { cmd.copy_buffer(*gpu, *readback, data.size()); })
                .has_value());

    auto bytes = device->mapped(*readback);
    REQUIRE(bytes.has_value());
    REQUIRE(bytes->size() == data.size());
    CHECK(std::memcmp(bytes->data(), data.data(), data.size()) == 0);

    CHECK(device->destroy(*gpu));
    CHECK(device->destroy(*readback));
    device->wait_idle();
    CHECK(device->validation_error_count() == 0);
}

TEST_CASE("texture with initial data is created and gets a bindless index") {
    const ValidationGuard guard;
    auto device = make_device();
    std::vector<std::byte> pixels(std::size_t{4} * 4 * 4, std::byte{0x7f});
    auto texture = device->create_texture({.width = 4, .height = 4, .debug_name = "test texture"}, pixels);
    REQUIRE_MESSAGE(texture.has_value(), (texture ? "" : texture.error().message));
    auto second = device->create_texture({.width = 2, .height = 2}, {});
    REQUIRE(second.has_value());
    CHECK(device->bindless_index(*texture) != device->bindless_index(*second));

    auto sampler = device->create_sampler({});
    REQUIRE(sampler.has_value());
    auto storage = device->create_buffer({.size = 64});
    REQUIRE(storage.has_value());

    CHECK(device->destroy(*texture));
    CHECK(device->destroy(*second));
    CHECK(device->destroy(*sampler));
    CHECK(device->destroy(*storage));
    device->wait_idle();
    CHECK(device->validation_error_count() == 0);
}

TEST_CASE("stale handle is rejected") {
    const ValidationGuard guard;
    auto device = make_device();
    auto buffer = device->create_buffer({.size = 16, .usage = ge::rhi::BufferUsage::Storage});
    REQUIRE(buffer.has_value());
    REQUIRE(device->destroy(*buffer));

    const std::array<std::byte, 4> bytes{};
    auto result = device->upload_buffer(*buffer, bytes);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ge::ErrorCode::InvalidArgument);
    CHECK_FALSE(device->destroy(*buffer));
    device->wait_idle();
    CHECK(device->validation_error_count() == 0);
}

TEST_CASE("upload past the end of a buffer is rejected") {
    const ValidationGuard guard;
    auto device = make_device();
    auto buffer = device->create_buffer({.size = 16});
    REQUIRE(buffer.has_value());
    const std::array<std::byte, 8> bytes{};
    auto result = device->upload_buffer(*buffer, bytes, 12);
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().code == ge::ErrorCode::InvalidArgument);
    CHECK(device->destroy(*buffer));
    device->wait_idle();
    CHECK(device->validation_error_count() == 0);
}

TEST_CASE("bindless slot is recycled only after the deferred destroy runs") {
    const ValidationGuard guard;
    auto device = make_device();
    auto first = device->create_buffer({.size = 16});
    REQUIRE(first.has_value());
    const ge::u32 index = device->bindless_index(*first);
    REQUIRE(device->destroy(*first));

    auto second = device->create_buffer({.size = 16});  // the GPU may still use `index`: it must not be reused yet
    REQUIRE(second.has_value());
    CHECK(device->bindless_index(*second) != index);

    device->wait_idle();  // runs the deferred destroy, which frees the slot
    auto third = device->create_buffer({.size = 16});
    REQUIRE(third.has_value());
    CHECK(device->bindless_index(*third) == index);
    CHECK(device->destroy(*second));
    CHECK(device->destroy(*third));
}

TEST_CASE("depth texture transitions to DepthAttachment without validation errors") {
    const ValidationGuard guard;
    auto device = make_device();
    auto depth = device->create_texture(
        {.width = 8, .height = 8, .format = ge::rhi::Format::D32Float, .usage = ge::rhi::TextureUsage::DepthAttachment},
        {});
    REQUIRE(depth.has_value());
    REQUIRE(device
                ->submit_immediate([&](ge::rhi::CommandList& cmd) {
                    cmd.texture_barrier(*depth, ge::rhi::TextureState::Undefined,
                                        ge::rhi::TextureState::DepthAttachment);
                })
                .has_value());
    CHECK(device->destroy(*depth));
}

TEST_CASE("resources left alive are released when the device is destroyed") {
    const ValidationGuard guard;
    auto device = make_device();
    // Deliberately never destroyed: the device must clean up (with a warning) instead of aborting in VMA.
    REQUIRE(device->create_buffer({.size = 32}).has_value());
    REQUIRE(device->create_texture({.width = 2, .height = 2}, {}).has_value());
    REQUIRE(device->create_sampler({}).has_value());
}

TEST_CASE("destroy buffer used by the previous frame") {
    const ValidationGuard guard;
    auto window = ge::Window::create({.title = "frames test", .width = 320, .height = 240});
    REQUIRE(window.has_value());
    auto surface = (*window)->native_surface();
    REQUIRE(surface.has_value());
    const auto size = (*window)->framebuffer_size();
    auto created = ge::rhi::vulkan::create_device({.enable_validation = true,
                                                   .surface = *surface,
                                                   .width = static_cast<ge::u32>(size.width),
                                                   .height = static_cast<ge::u32>(size.height)});
    REQUIRE_MESSAGE(created.has_value(), (created ? "" : created.error().message));
    auto& device = *created;

    auto src = device->create_buffer({.size = 64, .memory = ge::rhi::MemoryUsage::CpuToGpu});
    auto dst = device->create_buffer({.size = 64});
    REQUIRE(src.has_value());
    REQUIRE(dst.has_value());

    const auto run_frame = [&](bool copy) {
        auto frame = device->begin_frame(static_cast<ge::u32>(size.width), static_cast<ge::u32>(size.height));
        REQUIRE_MESSAGE(frame.has_value(), (frame ? "" : frame.error().message));
        REQUIRE(frame->has_value());
        auto& cmd = *(*frame)->cmd;
        if (copy) {
            cmd.copy_buffer(*src, *dst, 64);
        }
        cmd.texture_barrier((*frame)->backbuffer, ge::rhi::TextureState::Undefined,
                            ge::rhi::TextureState::ColorAttachment);
        cmd.begin_rendering({.color = {.texture = (*frame)->backbuffer, .clear = {0.1f, 0.2f, 0.3f, 1.0f}},
                             .width = (*frame)->width,
                             .height = (*frame)->height});
        cmd.end_rendering();
        cmd.texture_barrier((*frame)->backbuffer, ge::rhi::TextureState::ColorAttachment,
                            ge::rhi::TextureState::Present);
        REQUIRE(device->end_frame().has_value());
    };

    run_frame(true);
    CHECK(device->destroy(*src));  // still in use by the frame just submitted: must be deferred

    // Destroyed *while recording* the frame that uses it: tagged with the current frame, the tightest case for
    // the begin_frame collect arithmetic.
    auto during = device->create_buffer({.size = 64});
    REQUIRE(during.has_value());
    {
        auto frame = device->begin_frame(static_cast<ge::u32>(size.width), static_cast<ge::u32>(size.height));
        REQUIRE(frame.has_value());
        const std::optional<ge::rhi::Frame>& maybe = *frame;
        REQUIRE(maybe.has_value());
        if (maybe.has_value()) {  // explicit guard: clang-tidy cannot see through doctest's REQUIRE
            const ge::rhi::Frame& f = *maybe;
            f.cmd->copy_buffer(*dst, *during, 64);
            CHECK(device->destroy(*during));
            f.cmd->texture_barrier(f.backbuffer, ge::rhi::TextureState::Undefined, ge::rhi::TextureState::Present);
        }
        REQUIRE(device->end_frame().has_value());
    }
    for (int i = 0; i < 3; ++i) {
        run_frame(false);
    }
    // Both deferred buffers were collected by begin_frame itself, not left for shutdown.
    CHECK(static_cast<ge::rhi::vulkan::VulkanDevice*>(device.get())->pending_deletions() == 0);
    CHECK(device->destroy(*dst));
    device->wait_idle();
    CHECK(device->validation_error_count() == 0);
}

namespace {
    // A window-backed device for frame tests; the window must outlive the device.
    struct WindowDevice {
        std::unique_ptr<ge::Window> window;
        std::unique_ptr<ge::rhi::Device> device;
        ge::u32 width = 0;
        ge::u32 height = 0;
    };

    WindowDevice make_window_device(const char* title) {
        WindowDevice out;
        auto window = ge::Window::create({.title = title, .width = 320, .height = 240});
        REQUIRE(window.has_value());
        out.window = std::move(*window);
        auto surface = out.window->native_surface();
        REQUIRE(surface.has_value());
        const auto size = out.window->framebuffer_size();
        out.width = static_cast<ge::u32>(size.width);
        out.height = static_cast<ge::u32>(size.height);
        auto device = ge::rhi::vulkan::create_device(
            {.enable_validation = true, .surface = *surface, .width = out.width, .height = out.height});
        REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
        out.device = std::move(*device);
        return out;
    }
}  // namespace

TEST_CASE("depth attachment reused by consecutive frames has no write-after-write hazard") {
    // Frames in flight share one depth buffer: the Undefined -> DepthAttachment transition of frame N must be
    // ordered after frame N-1's depth writes (synchronization validation reports WRITE_AFTER_WRITE otherwise).
    const ValidationGuard guard;
    auto ctx = make_window_device("depth reuse test");
    auto depth = ctx.device->create_texture({.width = ctx.width,
                                             .height = ctx.height,
                                             .format = ge::rhi::Format::D32Float,
                                             .usage = ge::rhi::TextureUsage::DepthAttachment});
    REQUIRE(depth.has_value());
    for (int i = 0; i < 4; ++i) {
        auto frame = ctx.device->begin_frame(ctx.width, ctx.height);
        REQUIRE(frame.has_value());
        const std::optional<ge::rhi::Frame>& maybe = *frame;
        REQUIRE(maybe.has_value());
        if (maybe.has_value()) {
            const ge::rhi::Frame& f = *maybe;
            f.cmd->texture_barrier(f.backbuffer, ge::rhi::TextureState::Undefined,
                                   ge::rhi::TextureState::ColorAttachment);
            f.cmd->texture_barrier(*depth, ge::rhi::TextureState::Undefined, ge::rhi::TextureState::DepthAttachment);
            f.cmd->begin_rendering({.color = {.texture = f.backbuffer},
                                    .depth = ge::rhi::DepthAttachment{.texture = *depth},
                                    .width = f.width,
                                    .height = f.height});
            f.cmd->end_rendering();
            f.cmd->texture_barrier(f.backbuffer, ge::rhi::TextureState::ColorAttachment,
                                   ge::rhi::TextureState::Present);
        }
        REQUIRE(ctx.device->end_frame().has_value());
    }
    CHECK(ctx.device->destroy(*depth));
    ctx.device->wait_idle();
    CHECK(ctx.device->validation_error_count() == 0);
}

TEST_CASE("upload into a buffer that an in-flight frame reads is ordered after the read") {
    // upload_buffer is a separate submission: it must not overwrite the buffer before the frame's copy has read it.
    const ValidationGuard guard;
    auto ctx = make_window_device("upload ordering test");
    auto src = ctx.device->create_buffer({.size = 64});
    auto dst = ctx.device->create_buffer({.size = 64});
    REQUIRE(src.has_value());
    REQUIRE(dst.has_value());
    {
        auto frame = ctx.device->begin_frame(ctx.width, ctx.height);
        REQUIRE(frame.has_value());
        const std::optional<ge::rhi::Frame>& maybe = *frame;
        REQUIRE(maybe.has_value());
        if (maybe.has_value()) {
            const ge::rhi::Frame& f = *maybe;
            f.cmd->copy_buffer(*src, *dst, 64);
            f.cmd->texture_barrier(f.backbuffer, ge::rhi::TextureState::Undefined, ge::rhi::TextureState::Present);
        }
        REQUIRE(ctx.device->end_frame().has_value());
    }
    const std::array<std::byte, 64> data{};
    REQUIRE(ctx.device->upload_buffer(*src, data).has_value());  // the frame above may still be reading src
    CHECK(ctx.device->destroy(*src));
    CHECK(ctx.device->destroy(*dst));
    ctx.device->wait_idle();
    CHECK(ctx.device->validation_error_count() == 0);
}

TEST_CASE("texture pixels read back through copy_texture_to_buffer") {
    const ValidationGuard guard;
    auto device = make_device();
    auto target =
        device->create_texture({.width = 4,
                                .height = 4,
                                .format = ge::rhi::Format::RGBA8Unorm,
                                .usage = ge::rhi::TextureUsage::ColorAttachment | ge::rhi::TextureUsage::TransferSrc,
                                .debug_name = "readback target"});
    REQUIRE(target.has_value());
    auto readback = device->create_buffer({.size = ge::u64{4} * 4 * 4,
                                           .usage = ge::rhi::BufferUsage::TransferDst,
                                           .memory = ge::rhi::MemoryUsage::GpuToCpu,
                                           .debug_name = "pixel readback"});
    REQUIRE(readback.has_value());
    auto submitted = device->submit_immediate([&](ge::rhi::CommandList& cmd) {
        cmd.texture_barrier(*target, ge::rhi::TextureState::Undefined, ge::rhi::TextureState::ColorAttachment);
        cmd.begin_rendering({.color = {.texture = *target, .clear = {1, 0, 0, 1}}, .width = 4, .height = 4});
        cmd.end_rendering();
        cmd.texture_barrier(*target, ge::rhi::TextureState::ColorAttachment, ge::rhi::TextureState::TransferSrc);
        cmd.copy_texture_to_buffer(*target, *readback);
    });
    REQUIRE(submitted.has_value());
    auto bytes = device->mapped(*readback);
    REQUIRE(bytes.has_value());
    CHECK((*bytes)[0] == std::byte{255});
    CHECK((*bytes)[1] == std::byte{0});
    CHECK((*bytes)[63] == std::byte{255});  // last pixel's alpha
    CHECK(device->destroy(*target));
    CHECK(device->destroy(*readback));
    device->wait_idle();
    CHECK(device->validation_error_count() == 0);
}
