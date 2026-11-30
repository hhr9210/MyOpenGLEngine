#include "passes/SkyboxPass.h"
#include "MeshData.h"
#include "RenderStats.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>

void SkyboxPass::Execute(RenderContext& ctx) {
    auto& targets = *ctx.targets;
    auto& camera = *ctx.camera;
    Shader& sky = *ctx.shaders->skybox;

    glBindFramebuffer(GL_FRAMEBUFFER, targets.sceneFBO);
    unsigned int bufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glDrawBuffers(2, bufs);
    glViewport(0, 0, targets.width, targets.height);

    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE); // viewed from inside the cube
    sky.use();
    glm::mat4 view = glm::mat4(glm::mat3(camera.GetViewMatrix()));
    glm::mat4 projection = (ctx.temporal)
        ? ctx.temporal->projJittered
        : glm::perspective(
            glm::radians(camera.Zoom),
            (float)targets.width / (float)std::max(1u, targets.height),
            0.1f, 100.0f);
    sky.setMat4("view", view);
    sky.setMat4("projection", projection);
    sky.setFloat("bloomThreshold", ctx.scene->globals.bloomThreshold);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, targets.skybox.gl());
    MeshData::renderSkyboxCube();
    RenderStats::AddDraw(12);
    glDepthFunc(GL_LESS);
}
