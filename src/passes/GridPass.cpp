#include "passes/GridPass.h"
#include "RenderStats.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

void GridPass::EnsureMesh() {
    if (vao != 0) return;

    const float extent = 200.0f;
    const float verts[] = {
        -extent, -extent,
         extent, -extent,
         extent,  extent,
        -extent, -extent,
         extent,  extent,
        -extent,  extent,
    };

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glBindVertexArray(0);
}

void GridPass::Execute(RenderContext& ctx) {
    auto& scene = *ctx.scene;
    if (!scene.globals.showGrid) return;

    Shader* shader = ctx.shaders->grid;
    if (!shader || shader->ID == 0) return;

    EnsureMesh();

    auto& targets = *ctx.targets;
    auto& camera = *ctx.camera;

    const glm::mat4 viewProj = ctx.temporal
        ? ctx.temporal->viewProjUnjittered
        : glm::perspective(glm::radians(camera.Zoom),
              targets.height > 0 ? float(targets.width) / float(targets.height) : 1.0f,
              0.1f, 100.0f) * camera.GetViewMatrix();

    glBindFramebuffer(GL_FRAMEBUFFER, targets.sceneFBO);
    unsigned int buf[1] = { GL_COLOR_ATTACHMENT0 };
    glDrawBuffers(1, buf);
    glViewport(0, 0, targets.width, targets.height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    shader->use();
    shader->setMat4("viewProj", viewProj);
    shader->setVec3("camPos", camera.Position);
    shader->setFloat("fadeStart", 15.0f);
    shader->setFloat("fadeEnd", 90.0f);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    RenderStats::AddDraw(2);

    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}
