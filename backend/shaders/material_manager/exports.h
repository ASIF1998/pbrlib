#ifndef PBRLIB_MATERIAL_MANAGER_EXPORTS_GLSL
#define PBRLIB_MATERIAL_MANAGER_EXPORTS_GLSL

#include <physically_based_lighting/lit.h>

struct Material
{
    uint albedo;
    uint normal_map;
    uint metallic;
    uint roughness;
};

#if defined (PBRLIB_SHADER_GLSL)
    layout(set = PBRLIB_MATERIAL_MANAGER_SET_ID, binding = 0) uniform sampler2D materials_images[];

    layout(set = PBRLIB_MATERIAL_MANAGER_SET_ID, binding = 1) buffer readonly MaterialBuffer
    {
        Material materials[];
    };

    layout(set = PBRLIB_MATERIAL_MANAGER_SET_ID, binding = 2) buffer readonly LitBuffer
    {
        Lit lits[];
    };
#elif defined(PBRLIB_SHADER_SLANG)
    [[vk::binding(0, PBRLIB_MATERIAL_MANAGER_SET_ID)]] Sampler2D                    materials_images[];
    [[vk::binding(1, PBRLIB_MATERIAL_MANAGER_SET_ID)]] StructuredBuffer<Material>   materials;
    [[vk::binding(2, PBRLIB_MATERIAL_MANAGER_SET_ID)]] StructuredBuffer<Lit>        lits;
#endif

#endif
