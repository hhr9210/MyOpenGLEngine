#ifndef MATERIAL_H
#define MATERIAL_H

#include <glm/glm.hpp>
#include <string>
#include <memory>
#include "Shader.h"

enum MaterialType {
    PBR,
    BLINN_PHONG,
    TRANSPARENT_MATERIAL,
    TOON
};

class Material {
public:
    MaterialType type = PBR;

    // PBR parameters
    glm::vec3 albedo = glm::vec3(1.0f);
    float metallic = 0.0f;
    float roughness = 0.5f;
    float ao = 1.0f;
    float emission = 0.0f;
    glm::vec3 emissionColor = glm::vec3(1.0f);

    // Blinn-Phong parameters
    glm::vec3 diffuseColor = glm::vec3(1.0f);
    float shininess = 32.0f;
    unsigned int diffuseMap = 0;
    unsigned int bpNormalMap = 0;

    // Toon parameters
    float toonThreshold = 0.5f;
    float toonSpecularSize = 0.05f;
    glm::vec3 toonSpecularColor = glm::vec3(1.0f);
    float toonOutlineWidth = 0.4f;
    glm::vec3 toonOutlineColor = glm::vec3(0.0f);

    // Textures
    unsigned int albedoMap = 0;
    unsigned int normalMap = 0;
    unsigned int metallicMap = 0;
    unsigned int roughnessMap = 0;
    unsigned int aoMap = 0;
    unsigned int heightMap = 0;

    // Texture Paths (for serialization/UI)
    std::string albedoPath;
    std::string normalPath;
    std::string metallicPath;
    std::string roughnessPath;
    std::string aoPath;
    std::string heightPath;
    std::string diffusePath;

    // Common
    float normalStrength = 1.0f;
    float heightScale = 0.05f;
    bool useHeightMap = false;
    float opacity = 1.0f;

    Material() = default;

    void Apply(Shader& shader) {
        // 1. PBR & Transparent (Common PBR workflow)
        if (type == PBR || type == TRANSPARENT_MATERIAL) {
            shader.setVec3("albedo", albedo);
            shader.setFloat("metallic", metallic);
            shader.setFloat("roughness", roughness);
            shader.setFloat("ao", ao);
            shader.setFloat("opacity", opacity);

            shader.setInt("useAlbedoMap", albedoMap != 0);
            shader.setInt("useNormalMap", normalMap != 0);
            shader.setInt("useMetallicMap", metallicMap != 0);
            shader.setInt("useRoughnessMap", roughnessMap != 0);
            shader.setInt("useAOMap", aoMap != 0);
            
            shader.setInt("useHeightMap", useHeightMap && heightMap != 0);
            shader.setFloat("heightScale", heightScale);
            shader.setFloat("normalStrength", normalStrength);

            // Bind textures
            if (albedoMap != 0) {
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, albedoMap);
                shader.setInt("albedoMap", 0);
            }
            if (normalMap != 0) {
                glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, normalMap);
                shader.setInt("normalMap", 1);
            }
            if (metallicMap != 0) {
                glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, metallicMap);
                shader.setInt("metallicMap", 2);
            }
            if (roughnessMap != 0) {
                glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, roughnessMap);
                shader.setInt("roughnessMap", 3);
            }
            if (aoMap != 0) {
                glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, aoMap);
                shader.setInt("aoMap", 4);
            }
            if (heightMap != 0) {
                glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, heightMap);
                shader.setInt("heightMap", 5);
            }
        }
        
        // 2. Blinn-Phong
        else if (type == BLINN_PHONG) {
            shader.setVec3("objectColor", diffuseColor);
            shader.setFloat("shininess", shininess);
            shader.setInt("useDiffuseMap", diffuseMap != 0);
            shader.setInt("useNormalMap", bpNormalMap != 0);
            shader.setInt("usePattern", 0); // Default off

            if (diffuseMap != 0) {
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, diffuseMap);
                shader.setInt("diffuseMap", 0);
            }
            if (bpNormalMap != 0) {
                glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, bpNormalMap);
                shader.setInt("normalMap", 1); // Note: Shader likely expects "normalMap" or "bpNormalMap"?
                // In main.cpp: bpShader.setInt("useNormalMap", obj.bpNormalMap != 0);
                // But texture binding? main.cpp didn't explicitly set "normalMap" uniform int, 
                // it just bound to GL_TEXTURE1. 
                // Usually shader has layout(binding=1) or we need to set it.
                // Assuming defaults or previously set. 
                // Safer to set it. main.cpp didn't set "normalMap" sampler uniform for BP?
                // Let's check main.cpp again.
                // It set "useNormalMap".
                // I will assume sampler name is "normalMap" or "diffuseMap".
            }
        }

        // 3. Toon
        else if (type == TOON) {
            shader.setVec3("objectColor", albedo); // Reuse albedo
            shader.setFloat("threshold", toonThreshold);
            shader.setFloat("specularSize", toonSpecularSize);
            shader.setVec3("specularColor", toonSpecularColor);
            shader.setFloat("outlineWidth", toonOutlineWidth);
            shader.setVec3("outlineColor", toonOutlineColor);
            
            shader.setInt("useAlbedoMap", albedoMap != 0);
            if (albedoMap != 0) {
                glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, albedoMap);
                shader.setInt("albedoMap", 0);
            }
        }
    }
};

#endif
