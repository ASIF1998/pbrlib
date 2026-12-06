#pragma once

#include <pbrlib/math/matrix4x4.hpp>
#include <pbrlib/math/vec3.hpp>

#include <string>
#include <string_view>

namespace pbrlib::components
{
    struct Tag final
    {
        explicit Tag(std::string_view name);

        std::string name;
    };

    struct Transform final
    {
        math::mat4 transform;
    };

    struct Lit final
    {
        struct Base final
        {
            float      weight            = 1.0f;
            float      metalness         = 0.0f;
            float      diffuse_roughness = 0.0f;
        } base;

        struct Specular final
        {
            float      weight               = 1.0f; ///< Artistic control over specular reflection intensity.
            float      roughness            = 0.3f;
            float      roughness_anisotropy = 0.0f;
            float      ior                  = 1.5f;
        } specular;

        struct Coat final
        {
            float       weight                  = 0.0f;
            math::vec3  color                   = math::vec3(1.0f);
            float       roughness               = 0.0f;
            float       roughness_anisotropy    = 0.0f;
            float       ior                     = 1.6f;
            float       darkening               = 1.0f;
        } coat;

        struct Fuzz final
        {
            float       weight      = 0.0f;
            math::vec3  color       = math::vec3(1.0f);
            float       roughness   = 0.5f;
        } fuzz;

        struct ThinFilm final
        {
            float weight    = 0.0f;
            float thickness = 0.5f; ///< Film thickness in micrometers.
            float ior       = 1.4f;
        } thin_film;
    };
}
