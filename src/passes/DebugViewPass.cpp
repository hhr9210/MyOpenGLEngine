#include "passes/DebugViewPass.h"
#include "MeshData.h"
#include "RenderStats.h"

#include <glad/glad.h>

void DebugViewPass::Execute(RenderContext& ctx) {
    auto& scene = *ctx.scene;
    if (scene.globals.debugView <= 0) return;

    Shader* shader = ctx.shaders->debugView;
    if (!shader || shader->ID == 0) return;

    auto& targets = *ctx.targets;

    glBindFramebuffer(GL_FRAMEBUFFER, targets.viewportFBO);
    glViewport(0, 0, targets.width, targets.height);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);

    shader->use();
    shader->setInt("mode", scene.globals.debugView);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, targets.colorBuffers[0]);
    shader->setInt("texColor", 0);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, targets.gNormal);
    shader->setInt("texNormal", 1);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, targets.gDepth);
    shader->setInt("texDepth", 2);

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, targets.ssaoBlurColor);
    shader->setInt("texAO", 3);

    shader->setFloat("nearPlane", 0.1f);
    shader->setFloat("farPlane", 100.0f);

    MeshData::renderQuad();
    RenderStats::AddDraw(2);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
