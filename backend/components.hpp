#pragma once

#include <backend/renderer/vulkan/buffer.hpp>
#include <backend/renderer/vulkan/image.hpp>

#include <pbrlib/math/vec2.hpp>
#include <pbrlib/math/vec4.hpp>
#include <pbrlib/math/aabb.hpp>

namespace pbrlib
{
    class SceneItem;
}

namespace pbrlib::backend::components
{
    struct Renderable final
    {
        Renderable() = default;

        const SceneItem* ptr_item = nullptr;

        uint32_t material_id    = std::numeric_limits<uint32_t>::max();
        uint32_t lit_id         = std::numeric_limits<uint32_t>::max();

        uint32_t    instance_id     = std::numeric_limits<uint32_t>::max();
        size_t      vertex_count    = 0;
        size_t      index_count     = 0;

        pbrlib::math::AABB bbox;
    };

    struct PointLight final
    {
        size_t light_id = std::numeric_limits<size_t>::max();
    };
}
