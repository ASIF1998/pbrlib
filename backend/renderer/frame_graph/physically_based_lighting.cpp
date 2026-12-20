#include <backend/renderer/frame_graph/physically_based_lighting.hpp>
#include <backend/events.hpp>

#include <backend/renderer/vulkan/device.hpp>
#include <backend/renderer/vulkan/pipeline.hpp>
#include <backend/renderer/vulkan/pipeline_layout.hpp>
#include <backend/renderer/vulkan/command_buffer.hpp>
#include <backend/renderer/vulkan/gpu_marker_colors.hpp>

#include <backend/scene/material_manager.hpp>
#include <backend/scene/light_manager.hpp>

#include <backend/profiling.hpp>

#include <backend/logger/logger.hpp>
#include <backend/utils/paths.hpp>
#include <backend/utils/align_size.hpp>

#include <pbrlib/camera.hpp>

namespace pbrlib::backend
{
    PhysicallyBasedLighting::PhysicallyBasedLighting(vk::Device& device, vk::Image& dst_image) noexcept :
        RenderPass(device)
    {
        _result_descriptor_group.emplace(
            device,
            vk::builders::DescriptorSetLayout(device)
                .addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_COMPUTE_BIT),
            "[pbl] result descriptor set"
        );
    }

    bool PhysicallyBasedLighting::init(const RenderContext& context, uint32_t width, uint32_t height)
    {
        PBRLIB_PROFILING_ZONE_SCOPED;

        if (!RenderPass::init(context, width, height)) [[unlikely]]
        {
            log::error("[pbl] failed initialize");
            return false;
        }

        on([this] (const events::RecompilePipeline& event)
        {
            if (!createPipeline())
                log::error("[pbl] failed rebuild pipeline");
        });

        auto ptr_gbuffer_set = descriptorGroup(gbuffer_set_id);

        if (!ptr_gbuffer_set) [[unlikely]]
            throw exception::InvalidState("[pbl] failed initialize - gbuffer descriptor group is empty");

        const auto ptr_material_descriptor_group        = context.ptr_material_manager->descriptorGroup();
        const auto ptr_light_manager_descriptor_group   = context.ptr_light_manager->descriptorGroup();

        _pbl_descriptor_group.emplace(
            device(),
            vk::builders::DescriptorSetLayout(device())
                .addBinding(0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT),
            "[pbl] read/write result descriptor set"
        );

        const auto ptr_result_image = colorOutputAttach(AttachmentsTraits<PhysicallyBasedLighting>::dst_image);

        _pbl_descriptor_group->write ({
            .image                  = *ptr_result_image,
            .expected_image_layout  = VK_IMAGE_LAYOUT_GENERAL,
            .binding                = 0
        });

        descriptorGroup(material_manager_set_id, *ptr_material_descriptor_group);
        descriptorGroup(result_set_id, *_pbl_descriptor_group);
        descriptorGroup(light_manager_set_id, *ptr_light_manager_descriptor_group);

        constexpr VkPushConstantRange push_constant_range =
        {
            .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
            .offset     = 0,
            .size       = sizeof(PushConstants)
        };

        _pipeline_layout_handle = vk::builders::PipelineLayout(device())
            .addSetLayout(_pbl_descriptor_group->descriptorSetLayoutHandle())
            .addSetLayout(ptr_gbuffer_set->descriptorSetLayoutHandle())
            .addSetLayout(ptr_material_descriptor_group->descriptorSetLayoutHandle())
            .addSetLayout(ptr_light_manager_descriptor_group->descriptorSetLayoutHandle())
            .pushConstant(push_constant_range)
            .build();

        return createPipeline();
    }

    bool PhysicallyBasedLighting::createPipeline()
    {
        auto new_pipeline = vk::builders::ComputePipeline(device())
            .pipelineLayoutHandle(_pipeline_layout_handle)
            .shader(PBRLIB_ABS_PATH("backend/shaders/physically_based_lighting/calculate.comp.slang"))
            .build();

        _pipeline_handle = std::move(new_pipeline);

        return true;
    }

    void PhysicallyBasedLighting::render(vk::CommandBuffer& command_buffer)
    {
        PBRLIB_PROFILING_ZONE_SCOPED;

        if (context().ptr_light_manager->empty()) [[unlikely]]
            return ;

        const auto& camera = *context().ptr_camera;

        _push_constants.camera_position_ws  = math::vec4(camera.pos(), 1.0f);
        _push_constants.camera_direction_ws = math::vec4(math::normalize(camera.eye() - camera.pos()), 0.0f);

        command_buffer.write([this] (const auto command_buffer_handle)
        {
            PBRLIB_PROFILING_VK_ZONE_SCOPED(device(), command_buffer_handle, "[pbl] run-pipeline");

            vkCmdBindPipeline(command_buffer_handle, VK_PIPELINE_BIND_POINT_COMPUTE, _pipeline_handle);

            const std::array sets_descriptors
            {
                _pbl_descriptor_group->descriptorSetHandle(),
                descriptorGroup(gbuffer_set_id)->descriptorSetHandle(),
                context().ptr_material_manager->descriptorGroup()->descriptorSetHandle(),
                context().ptr_light_manager->descriptorGroup()->descriptorSetHandle()
            };

            vkCmdBindDescriptorSets (
                command_buffer_handle,
                VK_PIPELINE_BIND_POINT_COMPUTE,
                _pipeline_layout_handle, 0,
                static_cast<uint32_t>(sets_descriptors.size()), sets_descriptors.data(),
                0, nullptr
            );

            const VkPushConstantsInfo push_contants_info
            {
                .sType      = VK_STRUCTURE_TYPE_PUSH_CONSTANTS_INFO,
                .layout     = _pipeline_layout_handle,
                .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
                .size       = sizeof(PushConstants),
                .pValues    = &_push_constants
            };

            vkCmdPushConstants2(command_buffer_handle, &push_contants_info);

            const auto [width, height]     = size();
            const auto work_group_size     = static_cast<uint32_t>(device().workGroupSize());

            const auto local_size_x = backend::utils::alignSize(width, work_group_size) / work_group_size;
            const auto local_size_y = backend::utils::alignSize(height, work_group_size) / work_group_size;

            vkCmdDispatch(command_buffer_handle, local_size_x, local_size_y, 1);
        }, "[pbl] run-pipeline", vk::marker_colors::pbl);
    }

    VkPipelineStageFlags2 PhysicallyBasedLighting::srcStage() const noexcept
    {
        return _src_stage;
    }

    VkPipelineStageFlags2 PhysicallyBasedLighting::dstStage() const noexcept
    {
        return VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    }

    vk::DescriptorGroup* PhysicallyBasedLighting::resultDescriptorGroup() noexcept
    {
        return &_result_descriptor_group.value();
    }

    const vk::DescriptorGroup* PhysicallyBasedLighting::resultDescriptorGroup() const noexcept
    {
        return &_result_descriptor_group.value();
    }

    void PhysicallyBasedLighting::sync(Transition& transition)
    {
        transition.addSet(result_set_id)
            .bind(0, _src_stage, dstStage(), VK_IMAGE_LAYOUT_GENERAL);

        transition.addSet(gbuffer_set_id)
            .bind(0, _src_stage, dstStage(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
            .bind(1, _src_stage, dstStage(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
            .bind(2, _src_stage, dstStage(), VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
            .bind(3, _src_stage, dstStage(), VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);

        transition.addSet(material_manager_set_id)
            .bind(0, _src_stage, dstStage())
            .bind(1, _src_stage, dstStage());

        transition.addSet(light_manager_set_id)
            .bind(0, _src_stage, dstStage());
    }

    void PhysicallyBasedLighting::srcStage(VkPipelineStageFlags2 src_stage) noexcept
    {
        _src_stage = src_stage;
    }
}
