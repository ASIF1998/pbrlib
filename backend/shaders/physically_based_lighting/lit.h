#ifndef PBRLIB_PHYSICALLY_BASED_LIGHTING_LIT_H
#define PBRLIB_PHYSICALLY_BASED_LIGHTING_LIT_H

#if defined (PBRLIB_SHADER_GLSL)
    struct Lit
    {
        float   base_weight;
        float   base_metalness;
        float   base_diffuse_roughness;
        float   specular_weight;
        float   specular_roughness;
        float   specular_roughness_anisotropy;
        float   specular_ior;
        float   coat_weight;
        vec3    coat_color;
        float   coat_roughness;
        float   coat_roughness_anisotropy;
        float   coat_ior;
        float   coat_darkening;
        float   fuzz_weight;
        vec3    fuzz_color;
        float   fuzz_roughness;
        float   thin_film_weight;
        float   thin_film_thickness;
        float   thin_film_ior;
    };
#elif defined(PBRLIB_SHADER_SLANG)
    struct Lit
    {
        float   base_weight;
        float   base_metalness;
        float   base_diffuse_roughness;
        float   specular_weight;
        float   specular_roughness;
        float   specular_roughness_anisotropy;
        float   specular_ior;
        float   coat_weight;
        float3  coat_color;
        float   coat_roughness;
        float   coat_roughness_anisotropy;
        float   coat_ior;
        float   coat_darkening;
        float   fuzz_weight;
        float3  fuzz_color;
        float   fuzz_roughness;
        float   thin_film_weight;
        float   thin_film_thickness;
        float   thin_film_ior;
    };
#endif

#endif
