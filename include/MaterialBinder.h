#ifndef MATERIAL_BINDER_H
#define MATERIAL_BINDER_H

#include "Shader.h"
#include "Components.h"

namespace TexUnit {
    constexpr int Albedo     = 0;
    constexpr int Normal     = 1;
    constexpr int Metallic   = 2;
    constexpr int Roughness  = 3;
    constexpr int AO         = 4;
    constexpr int Height     = 5;
    constexpr int Diffuse    = 0;
    constexpr int BpNormal   = 1;
    constexpr int Shadow     = 10;
    constexpr int Skybox     = 11;
    constexpr int Irradiance = 12;
    constexpr int Prefilter  = 13;
    constexpr int BrdfLUT    = 14;
}

namespace MaterialBinder {
    void BindSamplerUnits(Shader& pbr, Shader& blinnPhong, Shader& toon);
    void BindPBR(Shader& shader, const MaterialComponent& mat);
    void BindBlinnPhong(Shader& shader, const MaterialComponent& mat);
    void BindToon(Shader& shader, const MaterialComponent& mat);
}

#endif
