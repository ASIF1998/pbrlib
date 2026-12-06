#include <backend/scene/material_manager.hpp>

#include <backend/components.hpp>
#include <pbrlib/components.hpp>

#include <backend/renderer/vulkan/device.hpp>
#include <backend/renderer/vulkan/pipeline_layout.hpp>

#include <backend/renderer/vulkan/check.hpp>

#include <pbrlib/scene/scene.hpp>
#include <pbrlib/exceptions.hpp>

#include <pbrlib/math/vec3.hpp>

namespace pbrlib::backend
{
    MaterialManager::MaterialManager(vk::Device& device) :
        _device (device)
    {
        constexpr auto format   = VK_FORMAT_R8G8B8A8_UNORM;
        constexpr auto usage    = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;

        _images.push_back (
            vk::builders::Image(_device)
                .addQueueFamilyIndex(_device.queue().family_index)
                .fillColor(math::vec3(0))
                .format(format)
                .name("default-image")
                .size(1, 1)
                .usage(usage)
                .build()
        );

        _sampler_handle = _device.createLinearSampler();

        constexpr auto stages  = VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

        constexpr auto max_image_count = 2500;

        _descriptor_group.emplace (
            device,
            vk::builders::DescriptorSetLayout(_device)
                .addBinding(Bindings::eImages, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, max_image_count, stages)
                .addBinding(Bindings::eMaterial, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, stages),
            "[material-system] descriptor-set-group"
        );
    }

    void MaterialManager::add (
        SceneItem&                  scene_item,
        std::string_view            material_name,
        const CompressedImageData&  albedo,
        const CompressedImageData&  normal_map,
        const CompressedImageData&  metallic,
        const CompressedImageData&  roughness
    )
    {
        PBRLIB_PROFILING_ZONE_SCOPED;

        if (scene_item.hasComponent<pbrlib::components::Lit>()) [[unlikely]]
        {
            const auto& tag = scene_item.getComponent<pbrlib::components::Tag>();
            throw exception::InvalidState(std::format("[material-system] scene item '{}' already has component::Lit", tag.name));
        }

        if (!scene_item.hasComponent<components::Renderable>()) [[unlikely]]
        {
            const auto& tag = scene_item.getComponent<pbrlib::components::Tag>();
            throw exception::InvalidState(std::format("[material-system] scene item '{}' doesn't have component::Renderable", tag.name));
        }
        
        const Material material
        {
            .albedo     = getImageId(albedo, std::format("[{}] - albedo", material_name)),
            .normal_map = getImageId(normal_map, std::format("[{}] - normal-map", material_name)),
            .metallic   = getImageId(metallic, std::format("[{}] - metallic", material_name)),
            .roughness  = getImageId(roughness, std::format("[{}] - roughness", material_name))
        };

        scene_item.addComponent<pbrlib::components::Lit>();
        _materials.push_back(material);

        _descriptor_set_is_changed = true;

        auto& renderable        = scene_item.getComponent<components::Renderable>();
        renderable.material_id  = static_cast<uint32_t>(_materials.size() - 1);
    }

    uint32_t MaterialManager::getImageId(const CompressedImageData& compressed_image, std::string_view name)
    {
        if (!compressed_image.ptr_data || !compressed_image.channels_per_pixel || !compressed_image.size) [[unlikely]]
            return _fallback_texture_id;

        const auto image_id = static_cast<uint32_t>(_images.size());

        _images.push_back (
            vk::decoders::Image(_device)
                .name(name)
                .channelsPerPixel(compressed_image.channels_per_pixel)
                .compressedImage(compressed_image.ptr_data, compressed_image.size)
                .decode()
        );

        return image_id;
    }

    void MaterialManager::update()
    {
        if (_descriptor_set_is_changed) [[unlikely]]
        {
            for (const auto i: std::views::iota(0u, _images.size()))
            {
                _descriptor_group->write ({
                    .image                  = _images[i],
                    .sampler_handle         = _sampler_handle,
                    .expected_image_layout  = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    .binding                = Bindings::eImages,
                    .array_element          = i
                });
            }

            _materials_indices_buffer = vk::builders::Buffer(_device)
                .addQueueFamilyIndex(_device.queue().family_index)
                .name("[material-system] material-indices")
                .size(_materials.size() * sizeof(Material))
                .type(vk::BufferType::eDeviceOnly)
                .usage(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT)
                .build();

            _materials_indices_buffer->write(std::span<const Material>(_materials), 0);

            _descriptor_group->write ({
                .buffer     = _materials_indices_buffer.value(),
                .size       = static_cast<uint32_t>(_materials_indices_buffer->size),
                .binding    = Bindings::eMaterial
            });

            _descriptor_set_is_changed = false;
        }
    }

    const vk::DescriptorGroup* MaterialManager::descriptorGroup() const noexcept
    {
        if (_descriptor_group) [[likely]]
            return &_descriptor_group.value();

        return nullptr;
    }

    size_t MaterialManager::imageCount() const noexcept
    {
        return _images.size();
    }

    size_t MaterialManager::materialCount() const noexcept
    {
        return _materials.size();
    }
}
