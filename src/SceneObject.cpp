#include "../include/SceneObject.h"

SceneObject::SceneObject(std::string n, ObjectType t, glm::vec3 pos, glm::vec3 sc) 
    : name(n), type(t), position(pos), rotation(0.0f), scale(sc) {
          
          material = std::make_shared<Material>();
          // Set some defaults if needed, though Material constructor does that.
          material->albedo = glm::vec3(0.5f, 0.0f, 0.0f);
          material->metallic = 0.5f;
          material->roughness = 0.5f;
          material->diffuseColor = glm::vec3(0.5f, 0.5f, 0.5f);
          material->shininess = 32.0f;

          if (t == POINT_LIGHT) {
              lightColor = glm::vec3(50.0f);
              scale = glm::vec3(0.2f);
          } else if (t == DIRECTIONAL_LIGHT) {
              lightColor = glm::vec3(5.0f);
          }
      }
