// VulkanDevice: graphics pipelines built from SPIR-V files (compiled from Slang by ge_add_shaders).

#include <array>
#include <fstream>
#include <vector>

#include "gengine/core/profile.hh"
#include "vk_device.hh"

namespace ge::rhi::vulkan {
    namespace {
        constexpr u32 kSpirvMagic = 0x07230203;

        std::unexpected<Error> vk_error(std::string_view what, VkResult result) {
            return make_error(ErrorCode::PlatformError, "{} failed (VkResult {})", what, static_cast<int>(result));
        }

        Result<std::vector<u32>> read_spirv(const std::filesystem::path& path) {
            std::ifstream file(path, std::ios::binary | std::ios::ate);
            if (!file) {
                return make_error(ErrorCode::IoError, "cannot open SPIR-V file {}", path.string());
            }
            const std::streamsize size = file.tellg();
            if (size < 0) {
                return make_error(ErrorCode::IoError, "cannot read SPIR-V file {}", path.string());
            }
            if (size == 0 || size % 4 != 0) {
                return make_error(ErrorCode::InvalidArgument, "{} is not SPIR-V: size {} is not a multiple of 4",
                                  path.string(), size);
            }
            std::vector<u32> words(static_cast<std::size_t>(size) / 4);
            file.seekg(0);
            if (!file.read(reinterpret_cast<char*>(words.data()), size)) {
                return make_error(ErrorCode::IoError, "cannot read SPIR-V file {}", path.string());
            }
            if (words.front() != kSpirvMagic) {
                return make_error(ErrorCode::InvalidArgument, "{} is not SPIR-V: missing magic number", path.string());
            }
            return words;
        }

        // Owns a shader module only for the duration of pipeline creation.
        class ShaderModule {
        public:
            explicit ShaderModule(VkDevice device) : device_(device) {}
            ~ShaderModule() { vkDestroyShaderModule(device_, module_, nullptr); }
            ShaderModule(const ShaderModule&) = delete;
            ShaderModule& operator=(const ShaderModule&) = delete;
            ShaderModule(ShaderModule&&) = delete;
            ShaderModule& operator=(ShaderModule&&) = delete;

            VkResult create(const std::vector<u32>& code) {
                const VkShaderModuleCreateInfo info{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                                    .codeSize = code.size() * sizeof(u32),
                                                    .pCode = code.data()};
                return vkCreateShaderModule(device_, &info, nullptr, &module_);
            }
            [[nodiscard]] VkShaderModule get() const { return module_; }

        private:
            VkDevice device_;
            VkShaderModule module_ = VK_NULL_HANDLE;
        };

        VkCompareOp to_vk_compare(CompareOp op) {
            switch (op) {
                case CompareOp::Less:
                    return VK_COMPARE_OP_LESS;
                case CompareOp::Greater:
                    return VK_COMPARE_OP_GREATER;
                case CompareOp::Always:
                    return VK_COMPARE_OP_ALWAYS;
            }
            return VK_COMPARE_OP_ALWAYS;
        }
    }  // namespace

    Result<PipelineHandle> VulkanDevice::create_graphics_pipeline(const PipelineDesc& desc) {
        GE_PROFILE_ZONE("rhi::create_graphics_pipeline");
        if (desc.color_format == Format::Undefined || desc.color_format == Format::D32Float) {
            return make_error(ErrorCode::InvalidArgument, "create_graphics_pipeline: invalid colour format");
        }
        if (desc.depth_format != Format::Undefined && desc.depth_format != Format::D32Float) {
            return make_error(ErrorCode::InvalidArgument, "create_graphics_pipeline: invalid depth format");
        }
        auto vertex_code = read_spirv(desc.vertex_spirv);
        if (!vertex_code) {
            return std::unexpected(vertex_code.error());
        }
        auto fragment_code = read_spirv(desc.fragment_spirv);
        if (!fragment_code) {
            return std::unexpected(fragment_code.error());
        }

        ShaderModule vertex(device_);
        if (const VkResult result = vertex.create(*vertex_code); result != VK_SUCCESS) {
            return vk_error("vkCreateShaderModule (vertex)", result);
        }
        ShaderModule fragment(device_);
        if (const VkResult result = fragment.create(*fragment_code); result != VK_SUCCESS) {
            return vk_error("vkCreateShaderModule (fragment)", result);
        }

        // ge_add_shaders keeps Slang's entry-point names in the SPIR-V (-fvk-use-entrypoint-name).
        const std::array<VkPipelineShaderStageCreateInfo, 2> stages{
            {{.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
              .stage = VK_SHADER_STAGE_VERTEX_BIT,
              .module = vertex.get(),
              .pName = "vertexMain"},
             {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
              .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
              .module = fragment.get(),
              .pName = "fragmentMain"}}};

        // Vertex pulling: shaders read vertices from bindless storage buffers, so there is no vertex input.
        const VkPipelineVertexInputStateCreateInfo vertex_input{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        const VkPipelineInputAssemblyStateCreateInfo input_assembly{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
            .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
        const VkPipelineViewportStateCreateInfo viewport{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};
        // Projection matrices flip Y for Vulkan, which keeps the usual winding, so FrontFace maps one to one.
        const VkPipelineRasterizationStateCreateInfo rasterization{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
            .polygonMode = VK_POLYGON_MODE_FILL,
            .cullMode = desc.cull == CullMode::Back ? VkCullModeFlags{VK_CULL_MODE_BACK_BIT}
                                                    : VkCullModeFlags{VK_CULL_MODE_NONE},
            .frontFace =
                desc.front_face == FrontFace::Clockwise ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE,
            .lineWidth = 1.0f};
        const VkPipelineMultisampleStateCreateInfo multisample{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
        const bool has_depth = desc.depth_format != Format::Undefined;
        const VkPipelineDepthStencilStateCreateInfo depth{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
            .depthTestEnable = has_depth ? VK_TRUE : VK_FALSE,
            .depthWriteEnable = has_depth && desc.depth_write ? VK_TRUE : VK_FALSE,
            .depthCompareOp = to_vk_compare(desc.depth_compare)};
        // The factors are ignored while blending is off.
        const VkPipelineColorBlendAttachmentState blend_attachment{
            .blendEnable = desc.blend == BlendMode::Alpha ? VK_TRUE : VK_FALSE,
            .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
            .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
            .colorBlendOp = VK_BLEND_OP_ADD,
            .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
            .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
            .alphaBlendOp = VK_BLEND_OP_ADD,
            .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
                              VK_COLOR_COMPONENT_A_BIT};
        const VkPipelineColorBlendStateCreateInfo blend{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
            .attachmentCount = 1,
            .pAttachments = &blend_attachment};
        constexpr std::array<VkDynamicState, 2> kDynamicStates{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        const VkPipelineDynamicStateCreateInfo dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                                                       .dynamicStateCount = static_cast<u32>(kDynamicStates.size()),
                                                       .pDynamicStates = kDynamicStates.data()};

        // Dynamic rendering: attachment formats replace a render pass.
        const VkFormat color_format = to_vk_format(desc.color_format);
        const VkPipelineRenderingCreateInfo rendering{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
            .colorAttachmentCount = 1,
            .pColorAttachmentFormats = &color_format,
            .depthAttachmentFormat = has_depth ? to_vk_format(desc.depth_format) : VK_FORMAT_UNDEFINED};

        const VkGraphicsPipelineCreateInfo info{.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                                                .pNext = &rendering,
                                                .stageCount = static_cast<u32>(stages.size()),
                                                .pStages = stages.data(),
                                                .pVertexInputState = &vertex_input,
                                                .pInputAssemblyState = &input_assembly,
                                                .pViewportState = &viewport,
                                                .pRasterizationState = &rasterization,
                                                .pMultisampleState = &multisample,
                                                .pDepthStencilState = &depth,
                                                .pColorBlendState = &blend,
                                                .pDynamicState = &dynamic,
                                                .layout = pipeline_layout_};
        VulkanPipeline pipeline;
        if (const VkResult result =
                vkCreateGraphicsPipelines(device_, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline.pipeline);
            result != VK_SUCCESS) {
            return vk_error("vkCreateGraphicsPipelines", result);
        }
        set_debug_name(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<u64>(pipeline.pipeline), desc.debug_name);
        return pipelines_.insert(pipeline);
    }

    bool VulkanDevice::destroy(PipelineHandle handle) {
        auto pipeline = pipelines_.remove(handle);
        if (!pipeline) {
            return false;
        }
        deletion_queue_.push(frame_index_, [this, p = *pipeline] { vkDestroyPipeline(device_, p.pipeline, nullptr); });
        return true;
    }
}  // namespace ge::rhi::vulkan
