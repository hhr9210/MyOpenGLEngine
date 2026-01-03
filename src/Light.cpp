#include "../include/Light.h"
#include "../include/GlobalState.h"
#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <iostream>

LightManager::LightManager() 
    : lightSpaceMatrix(1.0f), 
      currentDirLightDirection(-0.2f, -1.0f, -0.3f), 
      currentDirLightColor(0.0f) 
{
}

LightManager::~LightManager() {
    // Optional cleanup if needed, but usually OS handles it
    // glDeleteFramebuffers(1, &depthMapFBO);
    // glDeleteTextures(1, &depthMap);
}

void LightManager::Init() {
    // Configure Depth Map FBO
    glGenFramebuffers(1, &depthMapFBO);
    glGenTextures(1, &depthMap);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0, 1.0, 1.0, 1.0 };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
    
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void LightManager::UpdateLights(const std::vector<SceneObject>& sceneObjects) {
    currentLightPositions.clear();
    currentLightColors.clear();
    currentLightRadii.clear();
    
    currentDirLightDirection = glm::vec3(-0.2f, -1.0f, -0.3f);
    currentDirLightColor = glm::vec3(0.0f);

    for (const auto& obj : sceneObjects)
    {
        if (obj.type == POINT_LIGHT)
        {
            if (currentLightPositions.size() < 4) {
                currentLightPositions.push_back(obj.position);
                currentLightColors.push_back(obj.lightColor * obj.intensity);
                currentLightRadii.push_back(obj.radius);
            }
        }
        else if (obj.type == DIRECTIONAL_LIGHT)
        {
            currentDirLightDirection = obj.direction;
            currentDirLightColor = obj.lightColor * obj.intensity;
        }
    }

    // Fill remaining slots with black
    while (currentLightPositions.size() < 4) {
        currentLightPositions.push_back(glm::vec3(0.0f));
        currentLightColors.push_back(glm::vec3(0.0f));
        currentLightRadii.push_back(0.0f);
    }

    // Calculate Shadow Matrix
    glm::mat4 lightProjection, lightView;
    float near_plane = 1.0f, far_plane = 20.0f;
    lightProjection = glm::ortho(-10.0f, 10.0f, -10.0f, 10.0f, near_plane, far_plane);
    glm::vec3 shadowLightPos = -glm::normalize(currentDirLightDirection) * 10.0f;
    lightView = glm::lookAt(shadowLightPos, glm::vec3(0.0f), glm::vec3(0.0, 1.0, 0.0));
    lightSpaceMatrix = lightProjection * lightView;
}

void LightManager::BeginShadowPass(Shader& simpleDepthShader) {
    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glClear(GL_DEPTH_BUFFER_BIT);
    
    // Peter Panning fix
    glEnable(GL_CULL_FACE);
    glCullFace(GL_FRONT);

    simpleDepthShader.use();
    simpleDepthShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
}

void LightManager::EndShadowPass() {
    glCullFace(GL_BACK);
    glDisable(GL_CULL_FACE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    
    // Reset Viewport
    glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void LightManager::UploadUniforms(Shader& shader) {
    shader.use();
    
    for (int i = 0; i < 4; ++i) {
        shader.setVec3("lightPositions[" + std::to_string(i) + "]", currentLightPositions[i]);
        shader.setVec3("lightColors[" + std::to_string(i) + "]", currentLightColors[i]);
        shader.setFloat("lightRadii[" + std::to_string(i) + "]", currentLightRadii[i]);
    }
    
    shader.setVec3("dirLightDirection", currentDirLightDirection);
    shader.setVec3("dirLightColor", currentDirLightColor);
    shader.setMat4("lightSpaceMatrix", lightSpaceMatrix);
    
    shader.setInt("shadowMode", (int)g_ShadowMode);
    shader.setInt("pcssSamples", g_PCSSSampleCount);
    shader.setFloat("pcssSearchRadius", g_PCSSSearchRadius);
    shader.setFloat("pcssLightSize", g_PCSSLightSize);

    // Bind Shadow Map
    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    shader.setInt("shadowMap", 6);
}
