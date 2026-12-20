#include <backend/renderer/frame_graph/frame_graph.hpp>

#include <backend/renderer/canvas.hpp>

#include <backend/renderer/vulkan/device.hpp>
#include <backend/renderer/vulkan/gpu_marker_colors.hpp>
#include <backend/renderer/vulkan/check.hpp>
#include <backend/renderer/vulkan/sync.hpp>

#include <backend/renderer/frame_graph/compound_render_pass.hpp>
#include <backend/renderer/frame_graph/gbuffer_generator.hpp>
#include <backend/renderer/frame_graph/ssao.hpp>
#include <backend/renderer/frame_graph/filters/fxaa.hpp>
#include <backend/renderer/frame_graph/physically_based_lighting.hpp>

#include <backend/renderer/frame_graph/builders/ssao.hpp>
#include <backend/renderer/frame_graph/builders/gbuffer_generator.hpp>

#include <backend/logger/logger.hpp>

#include <pbrlib/config.hpp>

#include <pbrlib/scene/scene.hpp>

#include <pbrlib/exceptions.hpp>

#include <pbrlib/event_system.hpp>
#include <pbrlib/events.hpp>

#include <backend/utils/align_size.hpp>
#include <backend/shaders/gpu_cpu_constants.h>

namespace pbrlib::backend
{
    FrameGraph::FrameGraph (
        vk::Device&             device,
        const pbrlib::Config&   config,
        Canvas&                 canvas,
        MaterialManager&        material_manager,
        MeshManager&            mesh_manager,
        LightManager&           light_manager
    ) :
        _device (device),
        _canvas (canvas),
        _config (config)
    {
        _render_context.ptr_material_manager    = &material_manager;
        _render_context.ptr_mesh_manager        = &mesh_manager;
        _render_context.ptr_light_manager       = &light_manager;

        const auto [width, height] = _canvas.size();
        build(width, height);

        initFrameSync();

        on([this] (const events::ResizeWindow& event)
        {
            vkDeviceWaitIdle(_device.device());

            _render_passes_images.clear();
            _ptr_render_pass.reset();

            build(event.width, event.height);
        });
    }
}

namespace pbrlib::backend
{
    void FrameGraph::draw(const Camera& camera, std::span<const SceneItem*> items)
    {
        PBRLIB_PROFILING_ZONE_SCOPED;

        if (!_ptr_render_pass) [[unlikely]]
        {
            log::error("[frame-graph] failed draw scene because render pass is empty");
            return ;
        }

        updatePerFrameData(camera, items);

        if (_pre_render_callback)
            _pre_render_callback();

        auto command_buffer = _device.oneTimeSubmitCommandBuffer("command-buffer-for-draw");

        clearImages(command_buffer);

        _ptr_render_pass->draw(command_buffer);
        flush(command_buffer);
    }

    void FrameGraph::flush(vk::CommandBuffer& command_buffer)
    {
        const auto frame_index = _render_context.flight_frame_index;

        const auto fence_handle = _in_flight_fences[frame_index].handle();

        vk::sync(_device.device(), fence_handle);

        _device.submit(
            command_buffer,
            VK_NULL_HANDLE,
            VK_NULL_HANDLE,
            fence_handle
        );

        if (_post_render_callback)
            _post_render_callback();

        auto ptr_result = &_render_passes_images.at(AttachmentsTraits<FXAA>::result);

        if (_present_to_display_callback)
            _present_to_display_callback();

        auto change_layout_command_buffer = _device.oneTimeSubmitCommandBuffer("command-buffer-for-change-image-layout-to-present");
        ptr_result->transition(change_layout_command_buffer, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        _device.submit(change_layout_command_buffer);

        const auto available_semaphore          = _image_available_semaphores[frame_index].handle();
        const auto render_finished_semaphores   = _render_finished_semaphores[frame_index].handle();
        _canvas.present(ptr_result, available_semaphore, render_finished_semaphores);
    }

    void FrameGraph::drain()
    {
        VK_CHECK(vkDeviceWaitIdle(_device.device()));
    }
}

namespace pbrlib::backend
{
    std::unique_ptr<RenderPass> FrameGraph::buildGBufferGeneratorSubpass()
    {
        auto ptr_pos_uv_image           = &_render_passes_images.at(AttachmentsTraits<GBufferGenerator>::pos_uv);
        auto ptr_nor_tan_image          = &_render_passes_images.at(AttachmentsTraits<GBufferGenerator>::normal_tangent);
        auto ptr_mat_lit_index_image    = &_render_passes_images.at(AttachmentsTraits<GBufferGenerator>::material_lit_index);
        auto ptr_depth_stencil_image    = &_depth_buffer.value();

        return builders::GBufferGenerator(_device)
            .posUvImage(*ptr_pos_uv_image)
            .normalTangentImage(*ptr_nor_tan_image)
            .materialIndexImage(*ptr_mat_lit_index_image)
            .depthStencilImage(*ptr_depth_stencil_image)
            .build();
    }

    void FrameGraph::setupAA(CompoundRenderPass& compound_render_pass, vk::Image& image, settings::AA aa)
    {
        if (aa == settings::AA::eNone)
            return ;

        if (aa == settings::AA::eFXAA)
        {
            auto& result = _render_passes_images.at(AttachmentsTraits<FXAA>::result);

            auto ptr_fxaa = std::make_unique<FXAA>(_device, result);
            ptr_fxaa->apply(image);

            compound_render_pass.add(std::move(ptr_fxaa));
        }
    }

    void FrameGraph::build(uint32_t width, uint32_t height)
    {
        PBRLIB_PROFILING_ZONE_SCOPED;

        constexpr auto alignment = static_cast<uint32_t>(PBRLIB_WORK_GROUP_SIZE);

        width   = backend::utils::alignSize(width, alignment);
        height  = backend::utils::alignSize(height, alignment);

        createResources(width, height);

        auto ptr_render_pass = std::make_unique<CompoundRenderPass>(_device);

        auto ptr_gbuffer_generator = buildGBufferGeneratorSubpass();

        auto ptr_pos_uv         = &_render_passes_images.at(AttachmentsTraits<GBufferGenerator>::pos_uv);
        auto ptr_normal_tangent = &_render_passes_images.at(AttachmentsTraits<GBufferGenerator>::normal_tangent);

        auto ptr_ssao = builders::SSAO(_device)
            .ssaoImage(_render_passes_images.at(AttachmentsTraits<SSAO>::ssao))
            .blurImage(_render_passes_images.at(AttachmentsTraits<SSAO>::blur))
            .gbufferDescriptorGroup(ptr_gbuffer_generator->resultDescriptorGroup())
            .settings(_config.ssao)
            .srcStage(ptr_gbuffer_generator->dstStage())
            .build();

        auto ptr_pbl = std::make_unique<PhysicallyBasedLighting>(_device, _render_passes_images.at(AttachmentsTraits<PhysicallyBasedLighting>::dst_image));
        ptr_pbl->descriptorGroup(1, *ptr_gbuffer_generator->resultDescriptorGroup());
        ptr_pbl->srcStage(reinterpret_cast<const RenderPass*>(ptr_ssao.get())->dstStage());
        ptr_pbl->addColorOutput(AttachmentsTraits<PhysicallyBasedLighting>::dst_image, &_render_passes_images.at(AttachmentsTraits<PhysicallyBasedLighting>::dst_image));

        ptr_render_pass->add(std::move(ptr_gbuffer_generator));
        ptr_render_pass->add(std::move(ptr_ssao));
        ptr_render_pass->add(std::move(ptr_pbl));

        setupAA(*ptr_render_pass, _render_passes_images.at(AttachmentsTraits<PhysicallyBasedLighting>::dst_image), _config.aa);

        _ptr_render_pass = std::move(ptr_render_pass);

        if (!_ptr_render_pass->init(_render_context, width, height)) [[unlikely]]
            throw exception::InitializeError("[frame-graph] failed initialize render passes");
    }

    template<HasAttachments T>
    void createRenderPassImages(vk::Device& device, auto& images, uint32_t width, uint32_t height)
    {
        for (const auto [name, format, usage]: AttachmentsTraits<T>::metadata())
        {
            images.emplace(
                name,
                vk::builders::Image(device)
                    .size(width, height)
                    .format(format)
                    .usage(usage)
                    .addQueueFamilyIndex(device.queue().family_index)
                    .name(name)
                    .build()
            );
        }
    }

    void FrameGraph::createResources(uint32_t width, uint32_t height)
    {
        PBRLIB_PROFILING_ZONE_SCOPED;

        _depth_buffer = vk::builders::Image(_device)
            .size(width, height)
            .format(VK_FORMAT_D32_SFLOAT)
            .usage(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)
            .addQueueFamilyIndex(_device.queue().family_index)
            .name("depth-buffer")
            .build();

        createRenderPassImages<GBufferGenerator>(_device, _render_passes_images, width, height);
        createRenderPassImages<SSAO>(_device, _render_passes_images, width, height);
        createRenderPassImages<FXAA>(_device, _render_passes_images, width, height);
        createRenderPassImages<PhysicallyBasedLighting>(_device, _render_passes_images, width, height);
    }

    void FrameGraph::initFrameSync()
    {
        _image_available_semaphores.reserve(_canvas.framesInFlight());
        _render_finished_semaphores.reserve(_canvas.framesInFlight());
        _in_flight_fences.reserve(_canvas.framesInFlight());

        constexpr VkSemaphoreCreateInfo semaphore_create_info
        {
            .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO
        };

        constexpr VkFenceCreateInfo fence_create_info
        {
            .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
            .flags = VK_FENCE_CREATE_SIGNALED_BIT
        };

        for ([[maybe_unused]] const auto frame_index: std::views::iota(0u, _canvas.framesInFlight()))
        {
            _image_available_semaphores.emplace_back(vk::create(_device.device(), semaphore_create_info));
            _render_finished_semaphores.emplace_back(vk::create(_device.device(), semaphore_create_info));
            _in_flight_fences.emplace_back(vk::create(_device.device(), fence_create_info));
        }
    }
}

namespace pbrlib::backend
{
    void FrameGraph::updatePerFrameData(const Camera& camera, std::span<const SceneItem*> items)
    {
        PBRLIB_PROFILING_ZONE_SCOPED;

        _render_context.items       = items;
        _render_context.projection  = camera.projection();
        _render_context.view        = camera.view();
        _render_context.ptr_camera  = &camera;

        _render_context.flight_frame_index = (++_render_context.flight_frame_index) % _canvas.framesInFlight();
    }
}

namespace pbrlib::backend
{
    void FrameGraph::clearImages(vk::CommandBuffer& command_buffer)
    {
        for (auto& [_, image]: _render_passes_images)
            image.transition(command_buffer, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        command_buffer.write([this] (VkCommandBuffer command_buffer_handle)
        {
            constexpr VkClearColorValue clear_color = {0.0, 0.0, 0.0, 0.0};

            constexpr VkImageSubresourceRange range
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .levelCount = 1,
                .layerCount = 1
            };

            for (auto& [_, image]: _render_passes_images)
            {
                vkCmdClearColorImage(
                    command_buffer_handle,
                    image.handle.handle(), image.layout,
                    &clear_color,
                    1, &range
                );
            }
        }, "[frame-graph] clear-images", vk::marker_colors::clear);
    }
}

namespace pbrlib::backend
{
    void FrameGraph::preRenderCallback(const std::function<void()>& callback)
    {
        _pre_render_callback = callback;
    }

    void FrameGraph::postRenderCallback(const std::function<void()>& callback)
    {
        _post_render_callback = callback;
    }

    void FrameGraph::presentToDisplayCallback(const std::function<void()>& callback)
    {
        _present_to_display_callback = callback;
    }
}
