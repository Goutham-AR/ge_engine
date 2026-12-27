#include <doctest/doctest.h>
#include <imgui.h>
#include <imgui_internal.h>  // RegisterUserTexture

#include <array>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <utility>

#include "gengine/rhi/command_list.hh"
#include "gengine/rhi/device.hh"
#include "gengine/rhi_vulkan/vulkan_device.hh"
#include "imgui_renderer.hh"
#include "imgui_test_context.hh"

using namespace ge;
using namespace ge::editor;

// GPU tests (label "gpu"). GE_TEST_SHADER_DIR holds imgui.{vert,frag}.spv, built by ge_add_shaders.
namespace {
    constexpr u32 kSize = 64;
    using Pixel = std::array<u8, 4>;

    constexpr Pixel kClear{0, 0, 0, 255};
    constexpr ImU32 kRed = IM_COL32(255, 0, 0, 255);
    constexpr ImU32 kGreen = IM_COL32(0, 255, 0, 255);

    bool near(const Pixel& a, const Pixel& b, int tolerance) {
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (std::abs(int{a.at(i)} - int{b.at(i)}) > tolerance) {
                return false;
            }
        }
        return true;
    }

    struct Fixture {
        ImGuiTestContext context;
        std::unique_ptr<rhi::Device> device;
        std::unique_ptr<ImGuiRenderer> renderer;
        rhi::TextureHandle target;
        rhi::BufferHandle readback;
        std::array<Pixel, std::size_t{kSize} * kSize> pixels{};

        explicit Fixture(rhi::Format format = rhi::Format::RGBA8Unorm) {
            ImGui::GetIO().DisplaySize = {static_cast<float>(kSize), static_cast<float>(kSize)};
            auto created = rhi::vulkan::create_device({.enable_validation = true});
            REQUIRE_MESSAGE(created.has_value(), (created ? "" : created.error().message));
            device = std::move(*created);
            auto made = ImGuiRenderer::create(*device, GE_TEST_SHADER_DIR, format);
            REQUIRE_MESSAGE(made.has_value(), (made ? "" : made.error().message));
            renderer = std::move(*made);
            auto color =
                device->create_texture({.width = kSize,
                                        .height = kSize,
                                        .format = format,
                                        .usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::TransferSrc,
                                        .debug_name = "imgui test target"});
            auto buffer = device->create_buffer({.size = sizeof(pixels),
                                                 .usage = rhi::BufferUsage::TransferDst,
                                                 .memory = rhi::MemoryUsage::GpuToCpu,
                                                 .debug_name = "imgui test readback"});
            REQUIRE((color && buffer));
            target = *color;
            readback = *buffer;
        }

        ~Fixture() {
            renderer.reset();
            device->destroy(target);
            device->destroy(readback);
            device->wait_idle();
            CHECK(device->validation_error_count() == 0);
        }
        Fixture(const Fixture&) = delete;
        Fixture& operator=(const Fixture&) = delete;
        Fixture(Fixture&&) = delete;
        Fixture& operator=(Fixture&&) = delete;

        template <typename Fn>
        void draw(Fn&& ui) {
            ImGui::NewFrame();
            ui();
            ImGui::Render();
            record(*ImGui::GetDrawData());
        }

        void record(ImDrawData& data) {
            REQUIRE(renderer->update_textures(data).has_value());
            Result<void> rendered;
            auto submitted = device->submit_immediate([&](rhi::CommandList& cmd) {
                cmd.texture_barrier(target, rhi::TextureState::Undefined, rhi::TextureState::ColorAttachment);
                cmd.begin_rendering({.color = {.texture = target}, .width = kSize, .height = kSize});
                rendered = renderer->render(cmd, data);
                cmd.end_rendering();
                cmd.texture_barrier(target, rhi::TextureState::ColorAttachment, rhi::TextureState::TransferSrc);
                cmd.copy_texture_to_buffer(target, readback);
            });
            REQUIRE(submitted.has_value());
            REQUIRE_MESSAGE(rendered.has_value(), (rendered ? "" : rendered.error().message));
            auto bytes = device->mapped(readback);
            REQUIRE(bytes.has_value());
            std::memcpy(pixels.data(), bytes->data(), sizeof(pixels));
        }

        [[nodiscard]] Pixel pixel(u32 x, u32 y) const { return pixels.at((std::size_t{y} * kSize) + x); }
    };
}  // namespace

TEST_CASE("a filled rectangle keeps its colour") {
    // An sRGB target stores the encoded colour too, so both formats must read back the same bytes.
    rhi::Format format = rhi::Format::RGBA8Unorm;
    SUBCASE("linear target") { format = rhi::Format::RGBA8Unorm; }
    SUBCASE("sRGB target") { format = rhi::Format::RGBA8Srgb; }
    Fixture f(format);
    f.draw([] { ImGui::GetBackgroundDrawList()->AddRectFilled({8, 8}, {40, 40}, IM_COL32(200, 100, 50, 255)); });
    CHECK(near(f.pixel(20, 20), {200, 100, 50, 255}, 1));
    CHECK(f.pixel(50, 50) == kClear);
}

TEST_CASE("alpha blends over what is already drawn") {
    Fixture f;
    f.draw([] {
        ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, {64, 64}, IM_COL32(255, 255, 255, 255));
        ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, {64, 64}, IM_COL32(0, 0, 0, 128));
    });
    CHECK(near(f.pixel(20, 20), {127, 127, 127, 255}, 1));
}

TEST_CASE("clip rectangles limit drawing") {
    Fixture f;
    f.draw([] {
        ImDrawList* list = ImGui::GetBackgroundDrawList();
        list->PushClipRect({8, 8}, {20, 40});
        list->AddRectFilled({0, 0}, {64, 64}, kRed);
        list->PopClipRect();
    });
    CHECK(f.pixel(10, 20) == Pixel{255, 0, 0, 255});
    CHECK(f.pixel(30, 20) == kClear);
    CHECK(f.pixel(10, 5) == kClear);
}

TEST_CASE("clip rectangles outside the target are clamped or skipped") {
    Fixture f;
    f.draw([] {
        ImDrawList* list = ImGui::GetBackgroundDrawList();
        list->PushClipRect({-50, -50}, {10, 10});
        list->AddRectFilled({-50, -50}, {64, 64}, kRed);
        list->PopClipRect();
        list->PushClipRect({100, 100}, {200, 200});
        list->AddRectFilled({0, 0}, {200, 200}, kGreen);
        list->PopClipRect();
        list->PushClipRect({30, 30}, {30, 30});
        list->AddRectFilled({0, 0}, {64, 64}, kGreen);
        list->PopClipRect();
    });
    CHECK(f.pixel(5, 5) == Pixel{255, 0, 0, 255});
    CHECK(f.pixel(30, 30) == kClear);
}

TEST_CASE("every draw list and vertex offset draws its own vertices") {
    Fixture f;
    f.draw([] {
        ImDrawList* first = ImGui::GetBackgroundDrawList();
        // More than 65536 vertices in one list make ImGui start a command with a vertex offset (16-bit indices).
        for (int i = 0; i < 17000; ++i) {
            first->AddRectFilled({0, 0}, {1, 1}, kRed);
        }
        first->AddRectFilled({8, 8}, {24, 24}, kGreen);
        ImGui::GetForegroundDrawList()->AddRectFilled({40, 40}, {56, 56}, kRed);
        REQUIRE(first->CmdBuffer.back().VtxOffset > 0);
    });
    CHECK(f.pixel(16, 16) == Pixel{0, 255, 0, 255});
    CHECK(f.pixel(48, 48) == Pixel{255, 0, 0, 255});
    CHECK(f.pixel(30, 30) == kClear);
}

TEST_CASE("a texture update replaces the pixels") {
    ImTextureData texture;  // outlives the context, which keeps pointing at it until the next frame
    Fixture f;
    texture.Create(ImTextureFormat_RGBA32, 4, 4);
    texture.UseColors = true;
    texture.SetStatus(ImTextureStatus_WantCreate);
    const auto fill = [&](ImU32 color) {
        for (int i = 0; i < 16; ++i) {
            std::memcpy(texture.Pixels + (static_cast<std::ptrdiff_t>(i) * 4), &color, 4);
        }
    };
    const auto draw = [&] {
        f.draw([&] { ImGui::GetBackgroundDrawList()->AddImage(texture.GetTexRef(), {8, 8}, {40, 40}); });
    };
    ImGui::RegisterUserTexture(&texture);
    fill(IM_COL32_WHITE);
    draw();
    CHECK(texture.Status == ImTextureStatus_OK);
    CHECK(f.pixel(20, 20) == Pixel{255, 255, 255, 255});

    fill(kRed);
    texture.SetStatus(ImTextureStatus_WantUpdates);
    draw();
    CHECK(texture.Status == ImTextureStatus_OK);
    CHECK(f.pixel(20, 20) == Pixel{255, 0, 0, 255});

    texture.UnusedFrames = 1;
    texture.WantDestroyNextFrame = true;
    texture.SetStatus(ImTextureStatus_WantDestroy);
    f.draw([] {});
    ImGui::UnregisterUserTexture(&texture);
    CHECK(texture.Status == ImTextureStatus_Destroyed);
    CHECK(texture.TexID == ImTextureID_Invalid);
}

TEST_CASE("an image whose texture was destroyed is skipped") {
    Fixture f;
    const std::array<std::byte, 4> white{std::byte{255}, std::byte{255}, std::byte{255}, std::byte{255}};
    auto texture = f.device->create_texture({.width = 1, .height = 1, .debug_name = "stale image"}, white);
    REQUIRE(texture.has_value());
    const ImTextureID id = to_texture_id(*texture);
    CHECK(id != ImTextureID_Invalid);
    f.draw([&] { ImGui::GetBackgroundDrawList()->AddImage(id, {8, 8}, {40, 40}); });
    CHECK(f.pixel(20, 20) == Pixel{255, 255, 255, 255});
    f.device->destroy(*texture);
    f.draw([&] { ImGui::GetBackgroundDrawList()->AddImage(id, {8, 8}, {40, 40}); });
    CHECK(f.pixel(20, 20) == kClear);
}

// The editor does this when the swapchain format changes, after the frame's draw data was built.
TEST_CASE("a new renderer takes over the textures of the old one") {
    Fixture f;
    const auto text = [] {
        ImGui::GetBackgroundDrawList()->AddRectFilled({8, 8}, {40, 40}, kRed);
        ImGui::GetBackgroundDrawList()->AddText({0, 45}, kGreen, "text");
    };
    f.draw(text);
    ImGui::NewFrame();
    text();
    ImGui::Render();
    f.renderer.reset();
    auto made = ImGuiRenderer::create(*f.device, GE_TEST_SHADER_DIR, rhi::Format::RGBA8Unorm);
    REQUIRE(made.has_value());
    f.renderer = std::move(*made);
    f.record(*ImGui::GetDrawData());
    CHECK(f.pixel(20, 20) == Pixel{255, 0, 0, 255});
}
