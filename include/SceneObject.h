#ifndef SCENEOBJECT_H
#define SCENEOBJECT_H

#include <string>
#include <glm/glm.hpp>
#include <memory>
#include "Model.h"
#include "Material.h"

enum ObjectType {
    SPHERE,
    CUBE,
    PLANE,
    MODEL,
    POINT_LIGHT,
    DIRECTIONAL_LIGHT
};

struct SceneObject {
    std::string name;
    ObjectType type;
    glm::vec3 position;
    glm::vec3 rotation;
    glm::vec3 scale;
    
    // Material
    std::shared_ptr<Material> material;

    // Light Parameters (Keep here for now as they are not "Material")
    glm::vec3 lightColor = glm::vec3(50.0f);
    float intensity = 1.0f;
    float radius = 10.0f;
    glm::vec3 direction = glm::vec3(-0.2f, -1.0f, -0.3f);

    std::shared_ptr<Model> modelPtr = nullptr;
    std::string modelPath;
    
    SceneObject(std::string n, ObjectType t, glm::vec3 pos, glm::vec3 sc = glm::vec3(1.0f));
};

#endif
