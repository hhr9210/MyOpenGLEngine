#include "MaterialBinder.h"
#include <glad/glad.h>

void MaterialBinder::BindSamplerUnits(Shader& pbr, Shader& blinnPhong, Shader& toon) {
    pbr.use();
    pbr.setInt("albedoMap", TexUnit::Albedo);
    pbr.setInt("normalMap", TexUnit::Normal);
    pbr.setInt("metallicMap", TexUnit::Metallic);
    pbr.setInt("roughnessMap", TexUnit::Roughness);
    pbr.setInt("aoMap", TexUnit::AO);
    pbr.setInt("heightMap", TexUnit::Height);
    pbr.setInt("shadowMap", TexUnit::Shadow);
    pbr.setInt("skybox", TexUnit::Skybox);
    pbr.setInt("irradianceMap", TexUnit::Irradiance);
    pbr.setInt("prefilterMap", TexUnit::Prefilter);
    pbr.setInt("brdfLUT", TexUnit::BrdfLUT);

    blinnPhong.use();
    blinnPhong.setInt("diffuseMap", TexUnit::Diffuse);
    blinnPhong.setInt("normalMap", TexUnit::BpNormal);
    blinnPhong.setInt("shadowMap", TexUnit::Shadow);
    blinnPhong.setInt("skybox", TexUnit::Skybox);

    toon.use();
    toon.setInt("diffuseMap", TexUnit::Diffuse);
    toon.setInt("shadowMap", TexUnit::Shadow);
}

void MaterialBinder::BindPBR(Shader& shader, const MaterialComponent& mat) {
    glActiveTexture(GL_TEXTURE0 + TexUnit::Albedo);
    glBindTexture(GL_TEXTURE_2D, mat.albedoMap.gl());
    glActiveTexture(GL_TEXTURE0 + TexUnit::Normal);
    glBindTexture(GL_TEXTURE_2D, mat.normalMap.gl());
    glActiveTexture(GL_TEXTURE0 + TexUnit::Metallic);
    glBindTexture(GL_TEXTURE_2D, mat.metallicMap.gl());
    glActiveTexture(GL_TEXTURE0 + TexUnit::Roughness);
    glBindTexture(GL_TEXTURE_2D, mat.roughnessMap.gl());
    glActiveTexture(GL_TEXTURE0 + TexUnit::AO);
    glBindTexture(GL_TEXTURE_2D, mat.aoMap.gl());
    glActiveTexture(GL_TEXTURE0 + TexUnit::Height);
    glBindTexture(GL_TEXTURE_2D, mat.heightMap.gl());

    shader.setVec3("albedo", mat.albedo);
    shader.setFloat("metallic", mat.metallic);
    shader.setFloat("roughness", mat.roughness);
    shader.setFloat("ao", mat.ao);
    shader.setInt("useAlbedoMap", mat.albedoMap.valid());
    shader.setInt("useNormalMap", mat.normalMap.valid());
    shader.setInt("useMetallicMap", mat.metallicMap.valid());
    shader.setInt("useRoughnessMap", mat.roughnessMap.valid());
    shader.setInt("useAOMap", mat.aoMap.valid());
    shader.setInt("useHeightMap", mat.useHeightMap && mat.heightMap.valid());
    shader.setFloat("heightScale", mat.heightScale);
    shader.setFloat("normalStrength", mat.normalStrength);
    shader.setFloat("opacity", mat.opacity);
}

void MaterialBinder::BindBlinnPhong(Shader& shader, const MaterialComponent& mat) {
    glActiveTexture(GL_TEXTURE0 + TexUnit::Diffuse);
    glBindTexture(GL_TEXTURE_2D, mat.diffuseMap.gl());
    glActiveTexture(GL_TEXTURE0 + TexUnit::BpNormal);
    glBindTexture(GL_TEXTURE_2D, mat.bpNormalMap.gl());
    shader.setVec3("objectColor", mat.diffuseColor);
    shader.setFloat("shininess", mat.shininess);
    shader.setInt("useDiffuseMap", mat.diffuseMap.valid());
    shader.setInt("useNormalMap", mat.bpNormalMap.valid());
    shader.setInt("usePattern", 0);
    shader.setFloat("opacity", mat.opacity);
}

void MaterialBinder::BindToon(Shader& shader, const MaterialComponent& mat) {
    glActiveTexture(GL_TEXTURE0 + TexUnit::Diffuse);
    glBindTexture(GL_TEXTURE_2D, mat.diffuseMap.gl());
    shader.setVec3("objectColor", mat.diffuseColor);
    shader.setVec3("shadowTint", mat.toonShadowTint);
    shader.setVec3("specularColor", mat.toonSpecularColor);
    shader.setFloat("shadeThreshold", mat.toonShadeThreshold);
    shader.setFloat("specularSmoothness", mat.shininess);
    shader.setFloat("specularThreshold", mat.toonSpecularThreshold);
    shader.setInt("useDiffuseMap", mat.diffuseMap.valid());
    shader.setFloat("opacity", mat.opacity);
}
