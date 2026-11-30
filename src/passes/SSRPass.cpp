#include "passes/SSRPass.h"
#include "MeshData.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>

void SSRPass::Execute(RenderContext& ctx) {
    auto& scene = *ctx.scene;
    if (!scene.globals.ssr) return;

    auto& targets = *ctx.targets;
    auto& camera = *ctx.camera;
    Shader* ssr = ctx.shaders->ssr;
    if (!ssr || !targets.gDepth || !targets.gNormal) return;

    // Use unjittered projection — TAA jitter otherwise shows up as SSR banding/stripes
    glm::mat4 projection = (ctx.temporal)
        ? ctx.temporal->projUnjittered
        : glm::perspective(
            glm::radians(camera.Zoom),
            (float)targets.width / (float)std::max(1u, targets.height),
            0.1f, 100.0f);
    glm::mat4 invProjection = glm::inverse(projection);

    // Resolve into pingpong[0], then blit back onto scene color0
    glBindFramebuffer(GL_FRAMEBUFFER, targets.pingpongFBO[0]);
    glViewport(0, 0, targets.width, targets.height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);

    ssr->use();
    ssr->setMat4("projection", projection);
    ssr->setMat4("invProjection", invProjection);
    ssr->setVec2("resolution", glm::vec2((float)targets.width, (float)targets.height));
    ssr->setFloat("intensity", scene.globals.ssrIntensity);
    ssr->setFloat("maxDistance", scene.globals.ssrMaxDistance);
    ssr->setFloat("thickness", scene.globals.ssrThickness);
    ssr->setInt("maxSteps", scene.globals.ssrMaxSteps);
    ssr->setInt("binarySteps", 8);
    ssr->setFloat("nearPlane", 0.1f);
    ssr->setFloat("farPlane", 100.0f);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, targets.colorBuffers[0]);
    ssr->setInt("sceneColor", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, targets.gDepth);
    ssr->setInt("gDepth", 1);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, targets.gNormal);
    ssr->setInt("gNormal", 2);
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
