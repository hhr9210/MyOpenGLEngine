#ifndef COMPONENTS_H
#define COMPONENTS_H

#include "Model.h"
#include "ResourceHandle.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using Entity = uint32_t;
constexpr Entity NullEntity = 0;

enum class MeshType {
    Sphere = 0,
    Cube = 1,
    Model = 2
};

enum class LightType {
    Point = 0,
    Directional = 1,
    Spot = 2
};

enum MaterialType {
    PBR = 0,
    BLINN_PHONG = 1,
    TOON = 2
};

// Legacy ObjectType values kept for .scene file compatibility
enum ObjectType {
    SPHERE = 0,
    CUBE = 1,
    MODEL = 2,
    POINT_LIGHT = 3,
    DIRECTIONAL_LIGHT = 4,
    SPOT_LIGHT = 5
};

struct NameComponent {
    std::string value;
};

// Local TRS. World matrix = ParentWorld * LocalMatrix (see Scene::WorldMatrix).
struct Transform {
    glm::vec3 position{0.0f};
    glm::vec3 rotation{0.0f}; // degrees, local XYZ
    glm::vec3 scale{1.0f};

    void MarkDirty() const { dirty = true; }

    const glm::mat4& Matrix() const {
        if (dirty) {
            cachedMatrix = glm::mat4(1.0f);
            cachedMatrix = glm::translate(cachedMatrix, position);
            cachedMatrix = glm::rotate(cachedMatrix, glm::radians(rotation.x), glm::vec3(1, 0, 0));
            cachedMatrix = glm::rotate(cachedMatrix, glm::radians(rotation.y), glm::vec3(0, 1, 0));
            cachedMatrix = glm::rotate(cachedMatrix, glm::radians(rotation.z), glm::vec3(0, 0, 1));
            cachedMatrix = glm::scale(cachedMatrix, scale);
            dirty = false;
        }
        return cachedMatrix;
    }

private:
    mutable glm::mat4 cachedMatrix{1.0f};
    mutable bool dirty = true;
};

struct Hierarchy {
    Entity parent = NullEntity;
    std::vector<Entity> children;
};

struct MeshComponent {
    MeshType type = MeshType::Sphere;
    std::shared_ptr<Model> model;
    std::string modelPath;
    // Local-space bounds (filled when a model is loaded). Used by culling and
    // picking so we no longer assume every model is a unit box.
    glm::vec3 boundsMin{-1.0f};
    glm::vec3 boundsMax{1.0f};
};

struct LightComponent {
    LightType type = LightType::Point;
    glm::vec3 color{1.0f};
    float intensity = 1.0f;
    glm::vec3 direction{-0.2f, -1.0f, -0.3f};
    float range = 20.0f;
    float spotInnerDeg = 12.5f;
    float spotOuterDeg = 17.5f;
};

struct MaterialComponent {
    MaterialType type = PBR;

    glm::vec3 albedo{0.5f, 0.0f, 0.0f};
    float metallic = 0.5f;
    float roughness = 0.5f;
    float ao = 1.0f;

    glm::vec3 diffuseColor{0.5f};
    float shininess = 32.0f;
    TextureHandle diffuseMap;
    TextureHandle bpNormalMap;

    glm::vec3 toonShadowTint{0.45f, 0.45f, 0.55f};
    glm::vec3 toonSpecularColor{1.0f};
    glm::vec3 toonOutlineColor{0.05f, 0.05f, 0.08f};
    float toonShadeThreshold = 0.15f;
    float toonSpecularThreshold = 0.45f;
    float toonOutlineWidth = 0.012f;

    TextureHandle albedoMap;
    TextureHandle normalMap;
    TextureHandle metallicMap;
    TextureHandle roughnessMap;
    TextureHandle aoMap;
    TextureHandle heightMap;

    std::string albedoPath;
    std::string normalPath;
    std::string metallicPath;
    std::string roughnessPath;
    std::string aoPath;
    std::string heightPath;
    std::string diffusePath;

    float normalStrength = 1.0f;
    float heightScale = 0.05f;
    bool useHeightMap = false;

    // Transparency (alpha blend queue when transparent && opacity < 1)
    bool transparent = false;
    float opacity = 1.0f;

    bool IsTransparent() const { return transparent && opacity < 0.999f; }
};

inline ObjectType LegacyTypeFromComponents(bool hasMesh, MeshType mesh, bool hasLight, LightType light) {
    if (hasLight) {
        if (light == LightType::Directional) return DIRECTIONAL_LIGHT;
        if (light == LightType::Spot) return SPOT_LIGHT;
        return POINT_LIGHT;
    }
    if (hasMesh) {
        if (mesh == MeshType::Cube) return CUBE;
        if (mesh == MeshType::Model) return MODEL;
        return SPHERE;
    }
    return SPHERE;
}

#endif
