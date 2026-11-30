#include "passes/FXAAPass.h"
#include "MeshData.h"

#include <glad/glad.h>
#include <algorithm>

void FXAAPass::Execute(RenderContext& ctx) {
    auto& targets = *ctx.targets;
    auto& scene = *ctx.scene;
    // TAA already anti-aliases; skip FXAA when TAA is active.
    if (!scene.globals.fxaa || scene.globals.taa) return;
    if (!ctx.shaders->fxaa || targets.ldrFBO == 0) return;

    Shader& fxaa = *ctx.shaders->fxaa;

    glBindFramebuffer(GL_FRAMEBUFFER, targets.viewportFBO);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, targets.width, targets.height);
    glClearColor(0.05f, 0.05f, 0.05f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    fxaa.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, targets.ldrColor);
    fxaa.setInt("inputTexture", 0);
    fxaa.setVec2("inverseScreenSize", glm::vec2(
        1.0f / float(std::max(1u, targets.width)),
        1.0f / float(std::max(1u, targets.height))));
    MeshData::renderQuad();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
