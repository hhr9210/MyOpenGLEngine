#include "passes/BloomPass.h"
#include "MeshData.h"

#include <glad/glad.h>
#include <algorithm>

void BloomPass::Execute(RenderContext& ctx) {
    auto& targets = *ctx.targets;
    if (!ctx.scene->globals.bloom) {
        // Clear bloom result so tonemap adds nothing meaningful
        glBindFramebuffer(GL_FRAMEBUFFER, targets.pingpongFBO[0]);
        glViewport(0, 0, targets.width, targets.height);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        targets.bloomHorizontal = true; // tonemap reads pingpongColor[0]
        return;
    }

    Shader* down = ctx.shaders->bloomDown;
    Shader* combine = ctx.shaders->bloomCombine;
    if (!down || !combine || targets.bloomMipFBO[0] == 0) return;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);

    // --- Downsample chain from bright extract ---
    down->use();
    unsigned int src = targets.colorBuffers[1];
    int mw = (int)targets.width;
    int mh = (int)targets.height;
    for (int i = 0; i < FrameTargets::BloomMips; ++i) {
        mw = std::max(1, mw / 2);
        mh = std::max(1, mh / 2);
        glBindFramebuffer(GL_FRAMEBUFFER, targets.bloomMipFBO[i]);
        glViewport(0, 0, mw, mh);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, src);
        down->setInt("src", 0);
        MeshData::renderQuad();
        src = targets.bloomMipColor[i];
    }

    // --- Weighted combine into full-res pingpong[0] (LINEAR samples upsample) ---
    glBindFramebuffer(GL_FRAMEBUFFER, targets.pingpongFBO[0]);
    glViewport(0, 0, targets.width, targets.height);
    combine->use();
    combine->setInt("mipCount", FrameTargets::BloomMips);
    for (int i = 0; i < FrameTargets::BloomMips; ++i) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, targets.bloomMipColor[i]);
        combine->setInt("mip" + std::to_string(i), i);
    }
    MeshData::renderQuad();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    targets.bloomHorizontal = true; // tonemap reads pingpongColor[!true] == [0]
}
