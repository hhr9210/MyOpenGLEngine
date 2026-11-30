#include "passes/TonemapPass.h"
#include "MeshData.h"

#include <glad/glad.h>

void TonemapPass::Execute(RenderContext& ctx) {
    auto& targets = *ctx.targets;
    auto& scene = *ctx.scene;
    Shader& screen = *ctx.shaders->screen;

    // FXAA / TAA need an LDR intermediate; otherwise tonemap straight to viewport.
    const bool needLdr = (scene.globals.fxaa || scene.globals.taa) && targets.ldrFBO != 0;
    glBindFramebuffer(GL_FRAMEBUFFER, needLdr ? targets.ldrFBO : targets.viewportFBO);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, targets.width, targets.height);
    glClearColor(0.05f, 0.05f, 0.05f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    screen.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, targets.colorBuffers[0]);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, targets.pingpongColor[!targets.bloomHorizontal]);
    screen.setInt("bloom", scene.globals.bloom);
    screen.setFloat("bloomIntensity", scene.globals.bloomIntensity);
    screen.setFloat("exposure", scene.globals.exposure);
    screen.setFloat("gamma", scene.globals.gamma);
    screen.setInt("useACES", scene.globals.useACES ? 1 : 0);
    MeshData::renderQuad();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
