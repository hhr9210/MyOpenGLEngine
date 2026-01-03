#ifndef MAINRENDERER_H
#define MAINRENDERER_H

#include <vector>
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include "Camera.h"
#include "SceneObject.h"
#include "Light.h"
#include "SSAO.h"
#include "PostProcessor.h"
#include "Shader.h"

class MainRenderer {
public:
    MainRenderer();
    ~MainRenderer();

    void Initialize(int width, int height);
    void Resize(int width, int height);

    void Render(const Camera& camera, 
                const std::vector<SceneObject>& sceneObjects, 
                const SceneRenderRect& viewport,
                float deltaTime, float currentFrame);

    // Picking
    void RenderPicking(const Camera& camera, const std::vector<SceneObject>& sceneObjects);
    int GetEntityIDAt(int x, int y);

private:
    // Render Stages
    void RenderShadows(const std::vector<SceneObject>& sceneObjects);
    void RenderSSAO(const Camera& camera, const std::vector<SceneObject>& sceneObjects, const glm::mat4& projection, const glm::mat4& view);
    void RenderMainScene(const Camera& camera, const std::vector<SceneObject>& sceneObjects, const SceneRenderRect& viewport, const glm::mat4& projection, const glm::mat4& view);
    void RenderPostProcessing(const Camera& camera, const SceneRenderRect& viewport, float currentFrame);
    void RenderPointLights(const Camera& camera, const std::vector<SceneObject>& sceneObjects, const glm::mat4& projection, const glm::mat4& view);

    // Helpers
    void DrawSceneObject(const SceneObject& obj, Shader* shader);
    void ConfigureFramebuffers(int width, int height);

    // Sub-renderers and Managers
    LightManager m_LightManager;
    SSAO m_SSAORenderer;
    PostProcessor m_PostProcessor;

    // Shaders (Cached pointers from ResourceManager)
    Shader* m_PBRShader = nullptr;
    Shader* m_SimpleDepthShader = nullptr;
    Shader* m_SSAOGeometryShader = nullptr;
    Shader* m_LightSourceShader = nullptr;
    Shader* m_BackgroundShader = nullptr;

    // Framebuffer Resources
    unsigned int m_Framebuffer = 0;
    unsigned int m_TextureColorBufferMultiSampled = 0;
    unsigned int m_TextureColorBufferBlurMultiSampled = 0; // For Bloom
    unsigned int m_RBO = 0;
    
    unsigned int m_IntermediateFBO = 0;
    unsigned int m_ScreenTexture = 0;
    unsigned int m_BloomBlurTexture = 0;
    unsigned int m_IntermediateDepthTexture = 0;

    // PingPong Buffers for Blur/Bloom
    unsigned int m_PingpongFBO[2] = {0, 0};
    unsigned int m_PingpongColorbuffers[2] = {0, 0};

    // Picking Resources
    unsigned int m_PickingFBO = 0;
    unsigned int m_PickingTexture = 0;
    unsigned int m_PickingDepthBuffer = 0;

    // IBL Resources
    unsigned int m_IrradianceMap = 0;
    unsigned int m_PrefilterMap = 0;
    unsigned int m_BRDFLUT = 0;
    void GenerateIBLMaps();

    // Screen Dimensions
    int m_ScrWidth = 0;
    int m_ScrHeight = 0;
};

#endif
