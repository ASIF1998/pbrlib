#pragma once

#include <backend/renderer/vulkan/image.hpp>
#include <backend/renderer/vulkan/buffer.hpp>
#include <backend/renderer/vulkan/descriptor_group.hpp>

#include <limits>
#include <vector>

namespace pbrlib
{
    class Scene;
    class SceneItem;
}

namespace pbrlib::backend
{
    struct Material final
    {
        uint32_t albedo     = std::numeric_limits<uint32_t>::max();
        uint32_t normal_map = std::numeric_limits<uint32_t>::max();
        uint32_t metallic   = std::numeric_limits<uint32_t>::max();
        uint32_t roughness  = std::numeric_limits<uint32_t>::max();
    };

    struct CompressedImageData final
    {
        const uint8_t*  ptr_data            = nullptr;
        size_t          size                = 0;
        uint8_t         channels_per_pixel  = 0;
    };

    /// @todo проблема в том что нужен механизм который бы отслеживал изменения компонента lit и обновлял тут
    /// можно это сделать в методе update
    ///     - там должен быть компонент renderable от которого мы можем узнать
    struct alignas(16) Lit final
    {
        float       base_weight                     = 1.0f;
        float       base_metalness                  = 0.0f;
        float       base_diffuse_roughness          = 0.0f;
        float       specular_weight                 = 1.0f;
        float       specular_roughness              = 0.3f;
        float       specular_roughness_anisotropy   = 0.0f;
        float       specular_ior                    = 1.5f;
        float       coat_weight                     = 0.0f;
        math::vec3  coat_color                      = math::vec3(1.0f);
        float       coat_roughness                  = 0.0f;
        float       coat_roughness_anisotropy       = 0.0f;
        float       coat_ior                        = 1.6f;
        float       coat_darkening                  = 1.0f;
        float       fuzz_weight                     = 0.0f;
        math::vec3  fuzz_color                      = math::vec3(1.0f);
        float       fuzz_roughness                  = 0.5f;
        float       thin_film_weight                = 0.0f;
        float       thin_film_thickness             = 0.5f;
        float       thin_film_ior                   = 1.4f;
    };

    class MaterialManager final
    {
        uint32_t getImageId(const CompressedImageData& compressed_image, std::string_view name);

    public:
        struct Bindings
        {
            enum
            {
                eImages,
                eMaterial,
                eLit,

                eCount
            };
        };

        explicit MaterialManager(vk::Device& device, Scene& scene);

        MaterialManager(MaterialManager&& material_manager)         = delete;
        MaterialManager(const MaterialManager& material_manager)    = delete;

        MaterialManager& operator = (MaterialManager&& material_manager)        = delete;
        MaterialManager& operator = (const MaterialManager& material_manager)   = delete;

        void add (
            SceneItem&                  scene_item,
            std::string_view            material_name,
            const CompressedImageData&  albedo,
            const CompressedImageData&  normal_map,
            const CompressedImageData&  metallic,
            const CompressedImageData&  roughness
        );

        void update();

        [[nodiscard]] const vk::DescriptorGroup* descriptorGroup() const noexcept;

        [[nodiscard]] size_t imageCount()       const noexcept;
        [[nodiscard]] size_t materialCount()    const noexcept;

    private:
        vk::Device& _device;

        std::vector<vk::Image>  _images;
        std::vector<Material>   _materials;
        std::vector<Lit>        _lits;

        vk::SamplerHandle _sampler_handle;

        std::optional<vk::Buffer> _materials_indices_buffer;
        std::optional<vk::Buffer> _lits_buffer;

        bool _descriptor_set_is_changed = true;

        std::optional<vk::DescriptorGroup> _descriptor_group;

        static constexpr uint32_t _fallback_texture_id = 0;
    };
}
