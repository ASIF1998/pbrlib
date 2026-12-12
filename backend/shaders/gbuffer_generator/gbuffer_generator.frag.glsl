#version 460

#extension GL_GOOGLE_include_directive : enable

layout(location = 0) in flat uint  material_index;
layout(location = 1) in flat uint  lit_index;
layout(location = 2) in vec3       pos;
layout(location = 3) in vec3       normal;
layout(location = 4) in vec3       tangent;
layout(location = 5) in vec2       uv;

layout(location = 0) out vec4   gbuffer_pos_uv;
layout(location = 1) out vec4   gbuffer_normal_tangent;
layout(location = 2) out uvec2  gbuffer_material_lit_index;

#include <gbuffer_generator/packing.h>

void main()
{
    /// @todo add read/write lit index
    GBufferData data = GBufferData (
        pos,
        normal,
        tangent,
        uv,
        material_index,
        lit_index
    );

    pack(data, gbuffer_pos_uv, gbuffer_normal_tangent, gbuffer_material_lit_index);
}
