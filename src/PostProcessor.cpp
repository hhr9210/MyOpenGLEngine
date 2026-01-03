#include "../include/PostProcessor.h"
#include "../include/GlobalState.h"
#include "../include/SceneManager.h" // For SceneRenderRect if needed, though passed as params
#include "../include/ResourceManager.h"
#include <iostream>
#include <GLFW/glfw3.h> // For glfwGetFramebufferSize

PostProcessor::PostProcessor() 
{
}

void PostProcessor::Init()
{
    ResourceManager& rm = ResourceManager::GetInstance();
    screenShader = rm.LoadShader("screen", "shaders/screen_vs.glsl", "shaders/screen_fs.glsl");
    blurShader = rm.LoadShader("blur", "shaders/screen_vs.glsl", "shaders/blur_fs.glsl");

    screenShader->use();
    screenShader->setInt("screenTexture", 0);
    screenShader->setInt("bloomBlur", 1);
    screenShader->setInt("depthTexture", 2);
    blurShader->use();
    blurShader->setInt("image", 0);
}

PostProcessor::~PostProcessor() {}

unsigned int PostProcessor::RenderBlur(unsigned int sourceTexture, unsigned int* pingpongFBO, unsigned int* pingpongColorbuffers, int iterations) {
    bool horizontal = true, first_iteration = true;
    unsigned int amount = iterations;
    blurShader->use();
    glActiveTexture(GL_TEXTURE0);
    for (unsigned int i = 0; i < amount; i++)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[horizontal]);
        blurShader->setInt("horizontal", horizontal);
        glBindTexture(GL_TEXTURE_2D, first_iteration ? sourceTexture : pingpongColorbuffers[!horizontal]); 
        
        const auto& geo = ResourceManager::GetInstance().GetQuadGeometry();
        glBindVertexArray(geo.VAO);
        glDrawArrays(GL_TRIANGLES, 0, geo.vertexCount);

        horizontal = !horizontal;
        if (first_iteration) first_iteration = false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    
    // The last write was to pingpongColorbuffers[!horizontal] (since horizontal was flipped at end of loop)
    return pingpongColorbuffers[!horizontal];
}

void PostProcessor::RenderFinal(unsigned int sceneTexture, unsigned int bloomBlurTexture, unsigned int depthTexture, unsigned int normalTexture,
                                bool bloom, float bloomIntensity, bool fxaa, 
                                float exposure, float gamma,
                                const glm::mat4& invViewProj, const glm::mat4& view, const glm::mat4& projection, const glm::vec3& camPos, float nearPlane, float farPlane, float timeSeconds,
                                float renderX, float renderY, float renderW, float renderH) {
    screenShader->use();
    screenShader->setInt("screenTexture", 0);
    screenShader->setInt("bloomBlur", 1);
    screenShader->setInt("depthTexture", 2);
    screenShader->setInt("normalTexture", 3);
    
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneTexture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomBlurTexture);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, depthTexture);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, normalTexture);

    screenShader->setBool("bloom", bloom);
    screenShader->setFloat("bloomIntensity", bloomIntensity);
    screenShader->setBool("useFXAA", fxaa);
    screenShader->setFloat("exposure", exposure);
    screenShader->setFloat("gamma", gamma);
    // Use texture resolution for FXAA to ensure correct step size
    screenShader->setVec2("resolution", glm::vec2(renderW, renderH));
    // Default texture coordinate scale (1.0 means full texture)
    screenShader->setVec2("texCoordScale", glm::vec2(1.0f, 1.0f));

    screenShader->setMat4("invViewProj", invViewProj);
    screenShader->setMat4("view", view);
    screenShader->setMat4("projection", projection);
    screenShader->setVec3("camPos", camPos);
    screenShader->setFloat("nearPlane", nearPlane);
    screenShader->setFloat("farPlane", farPlane);
    screenShader->setFloat("timeSeconds", timeSeconds);

    screenShader->setInt("useVolumetricFog", g_UseVolumetricFog);
    screenShader->setVec3("volFogColor", g_VolFogColor);
    screenShader->setFloat("volFogDensity", g_VolFogDensity);
    screenShader->setFloat("volFogStartDistance", g_VolFogStartDistance);
    screenShader->setFloat("volFogMaxDistance", g_VolFogMaxDistance);
    screenShader->setFloat("volFogHeight", g_VolFogHeight);
    screenShader->setFloat("volFogHeightFalloff", g_VolFogHeightFalloff);
    screenShader->setFloat("volFogIntensity", g_VolFogIntensity);
    screenShader->setInt("volFogSteps", g_VolFogSteps);
    screenShader->setFloat("volFogNoiseScale", g_VolFogNoiseScale);
    screenShader->setFloat("volFogNoiseStrength", g_VolFogNoiseStrength);
    screenShader->setFloat("volFogNoiseSpeed", g_VolFogNoiseSpeed);
    screenShader->setVec3("volFogWindDir", g_VolFogWindDir);

    screenShader->setBool("useSSR", g_UseSSR);
    screenShader->setFloat("ssrIntensity", g_SSRIntensity);
    screenShader->setInt("ssrMaxSteps", g_SSRMaxSteps);
    screenShader->setFloat("ssrStepSize", g_SSRStepSize);
    screenShader->setFloat("ssrMaxDistance", g_SSRMaxDistance);
    screenShader->setFloat("ssrThickness", g_SSRThickness);
    screenShader->setFloat("ssrFresnelPower", g_SSRFresnelPower);
    screenShader->setFloat("ssrEdgeFade", g_SSREdgeFade);
    screenShader->setFloat("ssrRayBias", g_SSRRayBias);

    // Render to screen quad at specific viewport
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glViewport((GLint)renderX, (GLint)renderY, (GLint)renderW, (GLint)renderH);
    // Note: Clearing is usually done before, or we overwrite.
    // Here we are just drawing a quad.
    
    const auto& geo = ResourceManager::GetInstance().GetQuadGeometry();
    glBindVertexArray(geo.VAO);
    glDrawArrays(GL_TRIANGLES, 0, geo.vertexCount);
}

void PostProcessor::ExecutePostProcessing(unsigned int* colorBuffers, unsigned int* pingpongFBO, unsigned int* pingpongColorbuffers,
                                          unsigned int depthTexture, unsigned int normalTexture,
                                          const glm::mat4& view, const glm::mat4& projection, const glm::vec3& camPos,
                                          float currentFrame, float renderX, float renderY, float renderW, float renderH)
{
    // 1. Blur
    unsigned int blurredTexture = RenderBlur(colorBuffers[1], pingpongFBO, pingpongColorbuffers, g_BloomBlurIterations);

    // 2. Final Tone Mapping & Render to Screen
    // Clear default framebuffer first? main.cpp did:
    // glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    // glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // But since we set viewport to a sub-region, we might only want to clear that or assume full overwrite.
    // main.cpp logic was:
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glViewport((GLint)renderX, (GLint)renderY, (GLint)renderW, (GLint)renderH);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::mat4 invViewProj = glm::inverse(projection * view);

    RenderFinal(colorBuffers[0], blurredTexture, depthTexture, normalTexture,
        g_Bloom, g_BloomIntensityParam, g_AAMode == AA_FXAA, g_Exposure, g_Gamma,
        invViewProj, view, projection, camPos, 0.1f, 100.0f, currentFrame,
        renderX, renderY, renderW, renderH);
}
