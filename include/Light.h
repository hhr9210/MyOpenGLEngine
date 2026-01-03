#pragma once

#include <vector>
#include <glm/glm.hpp>
#include <glad/glad.h>
#include "SceneObject.h"
#include "Shader.h"

class LightManager {
public:
    LightManager();
    ~LightManager();

    void Init();
    void UpdateLights(const std::vector<SceneObject>& sceneObjects);
    
    // Shadow Pass Management
    void BeginShadowPass(Shader& simpleDepthShader);
    void EndShadowPass();

    // Uniform Uploads
    void UploadUniforms(Shader& shader);

    // Getters
    unsigned int GetDepthMap() const { return depthMap; }
    glm::mat4 GetLightSpaceMatrix() const { return lightSpaceMatrix; }
    glm::vec3 GetDirLightDirection() const { return currentDirLightDirection; }

private:
    unsigned int depthMapFBO = 0;
    unsigned int depthMap = 0;
    const unsigned int SHADOW_WIDTH = 2048;
    const unsigned int SHADOW_HEIGHT = 2048;

    glm::mat4 lightSpaceMatrix;

    // Current frame gathered light data
    std::vector<glm::vec3> currentLightPositions;
    std::vector<glm::vec3> currentLightColors;
    std::vector<float> currentLightRadii;

    glm::vec3 currentDirLightDirection;
    glm::vec3 currentDirLightColor;
};
