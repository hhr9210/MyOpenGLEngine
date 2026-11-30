#include "passes/TransparentPass.h"
#include "passes/ShadowPass.h"
#include "MeshData.h"
#include "MaterialBinder.h"
#include "RenderStats.h"
#include "TransformUtil.h"
#include "UniformBuffers.h"
#include "BoundsUtil.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <vector>

void TransparentPass::Execute(RenderContext& ctx) {
    auto& targets = *ctx.targets;
    auto& scene = *ctx.scene;
    auto& camera = *ctx.camera;

    struct Item {
        Entity e;
        float dist2;
    };
    std::vector<Item> items;
    items.reserve(scene.entities.size());

    const glm::mat4 viewProj = (ctx.temporal)
        ? ctx.temporal->viewProjUnjittered
        : (glm::perspective(glm::radians(camera.Zoom),
              targets.height > 0 ? float(targets.width) / float(targets.height) : 1.0f,
              0.1f, 100.0f) * camera.GetViewMatrix());
    const Frustum frustum = ExtractFrustum(viewProj);

    for (Entity e : scene.entities) {
        if (!scene.HasMesh(e) || scene.HasLight(e) || !scene.HasMaterial(e)) continue;
        const auto& mat = scene.materials.at(e);
        if (!mat.IsTransparent()) continue;
        AABB worldBounds = WorldMeshBounds(scene.meshes.at(e), scene.WorldMatrix(e));
        if (!FrustumIntersectsAABB(frustum, worldBounds)) continue;
        glm::vec3 d = scene.WorldPosition(e) - camera.Position;
        items.push_back({ e, glm::dot(d, d) });
    }
    if (items.empty()) return;

    std::sort(items.begin(), items.end(),
              [](const Item& a, const Item& b) { return a.dist2 > b.dist2; });

    glBindFramebuffer(GL_FRAMEBUFFER, targets.sceneFBO);
    unsigned int bufs[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glDrawBuffers(2, bufs);
    glViewport(0, 0, targets.width, targets.height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_CULL_FACE);

    if (ctx.ubos) ctx.ubos->BindForDraw();

    auto drawMesh = [&](const MeshComponent& mesh, Shader& shader) {
        if (mesh.type == MeshType::Sphere) MeshData::renderSphere();
        else if (mesh.type == MeshType::Cube) MeshData::renderCube();
        else if (mesh.type == MeshType::Model && mesh.model) mesh.model->Draw(shader);
    };

    for (const Item& item : items) {
        Entity e = item.e;
        const auto& mesh = scene.meshes.at(e);
        const auto& mat = scene.materials.at(e);

        Shader* current = ctx.shaders->blinnPhong;
        if (mat.type == PBR) current = ctx.shaders->pbr;
        else if (mat.type == TOON) current = ctx.shaders->toon;
        if (!current) continue;

        current->use();
        ShadowPass::UploadUniforms(*current, *ctx.lights, targets);

        if (mat.type == PBR || mat.type == BLINN_PHONG) {
            glActiveTexture(GL_TEXTURE0 + TexUnit::Skybox);
            glBindTexture(GL_TEXTURE_CUBE_MAP, targets.skybox.gl());
            current->setInt("skybox", TexUnit::Skybox);
        }
        if (mat.type == PBR) {
            glActiveTexture(GL_TEXTURE0 + TexUnit::Irradiance);
            glBindTexture(GL_TEXTURE_CUBE_MAP, targets.irradiance.gl());
            current->setInt("irradianceMap", TexUnit::Irradiance);
            glActiveTexture(GL_TEXTURE0 + TexUnit::Prefilter);
            glBindTexture(GL_TEXTURE_CUBE_MAP, targets.prefilter.gl());
            current->setInt("prefilterMap", TexUnit::Prefilter);
            glActiveTexture(GL_TEXTURE0 + TexUnit::BrdfLUT);
            glBindTexture(GL_TEXTURE_2D, targets.brdfLUT.gl());
            current->setInt("brdfLUT", TexUnit::BrdfLUT);
        }

        current->setMat4("model", scene.WorldMatrix(e));
        if (mat.type == PBR) MaterialBinder::BindPBR(*current, mat);
        else if (mat.type == TOON) MaterialBinder::BindToon(*current, mat);
        else MaterialBinder::BindBlinnPhong(*current, mat);
        drawMesh(mesh, *current);
        RenderStats::AddDraw(mesh.type == MeshType::Sphere ? 64 * 64 * 2
                              : mesh.type == MeshType::Cube ? 12
                              : (mesh.model ? mesh.model->TriangleCount() : 0));
    }

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}
