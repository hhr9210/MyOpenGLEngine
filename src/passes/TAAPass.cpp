#include "passes/TAAPass.h"
#include "MeshData.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>

void TAAPass::Execute(RenderContext& ctx) {
    auto& targets = *ctx.targets;
    auto& scene = *ctx.scene;
    if (!scene.globals.taa) return;
    if (!ctx.shaders->taa || !ctx.temporal) return;
    if (targets.ldrFBO == 0 || targets.historyFBO[0] == 0) return;

    const TemporalFrame& t = *ctx.temporal;
    Shader& taa = *ctx.shaders->taa;

    const int write = targets.historyIndex;
    const int read = 1 - write;

    glBindFramebuffer(GL_FRAMEBUFFER, targets.historyFBO[write]);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, targets.width, targets.height);

    taa.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, targets.ldrColor);
    taa.setInt("currentColor", 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, targets.historyColor[read]);
    taa.setInt("historyColor", 1);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, targets.gDepth);
    taa.setInt("gDepth", 2);

    taa.setMat4("invViewProj", glm::inverse(t.viewProjJittered));
    taa.setMat4("prevViewProj", t.prevViewProjJittered);
    taa.setVec2("texelSize", glm::vec2(
        1.0f / float(std::max(1u, targets.width)),
        1.0f / float(std::max(1u, targets.height))));

    // Warm-up: lean on current frame for the first ~12 resolves so jitter
    // doesn't flash before history has enough samples.
    float feedback = scene.globals.taaFeedback;
    if (t.historyValid && t.warmFrames < 12) {
        float w = float(t.warmFrames) / 12.0f;
        // smoothstep
        w = w * w * (3.0f - 2.0f * w);
        feedback = feedback * w;
    }
    taa.setFloat("feedback", feedback);
    taa.setBool("historyValid", t.historyValid);

    MeshData::renderQuad();

    // Copy resolve into editor viewport
    glBindFramebuffer(GL_FRAMEBUFFER, targets.viewportFBO);
    glClear(GL_COLOR_BUFFER_BIT);
    // Reuse FXAA-less path: draw history write with a fullscreen copy via taa early-out
    // Simplest: blit
    glBindFramebuffer(GL_READ_FRAMEBUFFER, targets.historyFBO[write]);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, targets.viewportFBO);
    glBlitFramebuffer(0, 0, targets.width, targets.height,
                      0, 0, targets.width, targets.height,
                      GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    targets.historyIndex = read;
}
