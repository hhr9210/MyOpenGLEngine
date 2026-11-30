#include "passes/SSAOPass.h"
#include "MeshData.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <string>

void SSAOPass::Execute(RenderContext& ctx) {
    auto& scene = *ctx.scene;
    if (!scene.globals.ssao) return;

    auto& targets = *ctx.targets;
    auto& camera = *ctx.camera;
    Shader* ssao = ctx.shaders->ssao;
    Shader* blur = ctx.shaders->ssaoBlur;
    Shader* apply = ctx.shaders->ssaoApply;
    if (!ssao || !blur || !apply) return;
    if (!targets.gDepth || !targets.gNormal || !targets.ssaoFBO) return;

    const int sw = (int)std::max(1u, targets.ssaoWidth);
    const int sh = (int)std::max(1u, targets.ssaoHeight);

    glm::mat4 projection = (ctx.temporal)
        ? ctx.temporal->projJittered
        : glm::perspective(
            glm::radians(camera.Zoom),
            (float)targets.width / (float)std::max(1u, targets.height),
            0.1f, 100.0f);
    glm::mat4 invProjection = glm::inverse(projection);

    // --- Generate at half resolution ---
    glBindFramebuffer(GL_FRAMEBUFFER, targets.ssaoFBO);
    glViewport(0, 0, sw, sh);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glClearColor(1, 1, 1, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    ssao->use();
    ssao->setMat4("projection", projection);
    ssao->setMat4("invProjection", invProjection);
    ssao->setFloat("radius", scene.globals.ssaoRadius);
    ssao->setFloat("bias", scene.globals.ssaoBias);
    ssao->setInt("kernelSize", scene.globals.ssaoKernelSize);
    // Noise tile relative to SSAO resolution
    ssao->setVec2("noiseScale", glm::vec2((float)sw / 4.0f, (float)sh / 4.0f));

    for (int i = 0; i < 64; ++i)
        ssao->setVec3("samples[" + std::to_string(i) + "]", targets.ssaoKernel[i]);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, targets.gDepth);
    ssao->setInt("gDepth", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, targets.gNormal);
    ssao->setInt("gNormal", 1);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, targets.ssaoNoise);
    ssao->setInt("texNoise", 2);
    MeshData::renderQuad();

    // --- Blur (still half-res) ---
    glBindFramebuffer(GL_FRAMEBUFFER, targets.ssaoBlurFBO);
    glClear(GL_COLOR_BUFFER_BIT);
    blur->use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, targets.ssaoColor);
    blur->setInt("ssaoInput", 0);
    MeshData::renderQuad();

    // --- Apply at full resolution (linear upsample of SSAO) ---
    glViewport(0, 0, targets.width, targets.height);
    glBindFramebuffer(GL_FRAMEBUFFER, targets.pingpongFBO[0]);
    apply->use();
    apply->setFloat("strength", scene.globals.ssaoStrength);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, targets.colorBuffers[0]);
    apply->setInt("sceneColor", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, targets.ssaoBlurColor);
    apply->setInt("ssao", 1);
    MeshData::renderQuad();

    glBindFramebuffer(GL_READ_FRAMEBUFFER, targets.pingpongFBO[0]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, targets.sceneFBO);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    glBlitFramebuffer(0, 0, targets.width, targets.height,
                      0, 0, targets.width, targets.height,
                      GL_COLOR_BUFFER_BIT, GL_NEAREST);

    unsigned int attachments[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glBindFramebuffer(GL_FRAMEBUFFER, targets.sceneFBO);
    glDrawBuffers(2, attachments);

    glEnable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
