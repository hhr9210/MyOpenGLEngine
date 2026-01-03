#ifndef POSTPROCESSOR_H
#define POSTPROCESSOR_H

#include <glad/glad.h>
#include <glm/glm.hpp>
#include "Shader.h"

class PostProcessor {
public:
    Shader* screenShader;
    Shader* blurShader;

    PostProcessor();
    ~PostProcessor();

    void Init();

    unsigned int RenderBlur(unsigned int sourceTexture, unsigned int* pingpongFBO, unsigned int* pingpongColorbuffers, int iterations);
    void RenderFinal(unsigned int sceneTexture, unsigned int bloomBlurTexture, unsigned int depthTexture, unsigned int normalTexture,
                     bool bloom, float bloomIntensity, bool fxaa, 
                     float exposure, float gamma,
                     const glm::mat4& invViewProj, const glm::mat4& view, const glm::mat4& projection, const glm::vec3& camPos, float nearPlane, float farPlane, float timeSeconds,
                     float renderX, float renderY, float renderW, float renderH);

    // New unified method
    void ExecutePostProcessing(unsigned int* colorBuffers, unsigned int* pingpongFBO, unsigned int* pingpongColorbuffers,
                               unsigned int depthTexture, unsigned int normalTexture,
                               const glm::mat4& view, const glm::mat4& projection, const glm::vec3& camPos,
                               float currentFrame, float renderX, float renderY, float renderW, float renderH);
};

#endif
