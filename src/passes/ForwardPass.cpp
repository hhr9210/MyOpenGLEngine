#include "passes/ForwardPass.h"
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

namespace {

struct DrawItem {
    Entity e = NullEntity;
    MaterialType matType = PBR;
    unsigned int sortKey = 0;
};

unsigned int MaterialSortTex(const MaterialComponent& mat) {
    if (mat.type == PBR && mat.albedoMap.valid()) return mat.albedoMap.gl();
    if (mat.type == BLINN_PHONG && mat.diffuseMap.valid()) return mat.diffuseMap.gl();
    if (mat.type == TOON && mat.diffuseMap.valid()) return mat.diffuseMap.gl();
    return 0;
}

int MeshTriangleCount(const MeshComponent& mesh) {
    if (mesh.type == MeshType::Sphere) return 64 * 64 * 2;
    if (mesh.type == MeshType::Cube) return 12;
    return mesh.model ? mesh.model->TriangleCount() : 0;
}

} // namespace

void ForwardPass::Execute(RenderContext& ctx) {
    auto& targets = *ctx.targets;
    auto& lights = *ctx.lights;
    auto& scene = *ctx.scene;

    glBindFramebuffer(GL_FRAMEBUFFER, targets.sceneFBO);
    unsigned int mrt[3] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };
    glDrawBuffers(3, mrt);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glDepthMask(GL_TRUE);
    glDisable(GL_STENCIL_TEST);
    glStencilMask(0xFF);
    glViewport(0, 0, targets.width, targets.height);

    if (ctx.ubos) ctx.ubos->BindForDraw();

    // Environment + shadow sampler once per lighting shader (frame/lights/CSM via UBO)
    auto bindEnv = [&](Shader* s, bool pbr) {
        if (!s) return;
        s->use();
        ShadowPass::UploadUniforms(*s, lights, targets);
        if (pbr || s == ctx.shaders->blinnPhong) {
            glActiveTexture(GL_TEXTURE0 + TexUnit::Skybox);
            glBindTexture(GL_TEXTURE_CUBE_MAP, targets.skybox.gl());
            s->setInt("skybox", TexUnit::Skybox);
        }
        if (pbr) {
            glActiveTexture(GL_TEXTURE0 + TexUnit::Irradiance);
            glBindTexture(GL_TEXTURE_CUBE_MAP, targets.irradiance.gl());
            s->setInt("irradianceMap", TexUnit::Irradiance);
            glActiveTexture(GL_TEXTURE0 + TexUnit::Prefilter);
            glBindTexture(GL_TEXTURE_CUBE_MAP, targets.prefilter.gl());
            s->setInt("prefilterMap", TexUnit::Prefilter);
            glActiveTexture(GL_TEXTURE0 + TexUnit::BrdfLUT);
            glBindTexture(GL_TEXTURE_2D, targets.brdfLUT.gl());
            s->setInt("brdfLUT", TexUnit::BrdfLUT);
        }
    };
    bindEnv(ctx.shaders->pbr, true);
    bindEnv(ctx.shaders->blinnPhong, false);
    bindEnv(ctx.shaders->toon, false);

    auto drawMesh = [&](const MeshComponent& mesh, Shader& shader) {
        if (mesh.type == MeshType::Sphere) MeshData::renderSphere();
        else if (mesh.type == MeshType::Cube) MeshData::renderCube();
        else if (mesh.type == MeshType::Model && mesh.model) mesh.model->Draw(shader);
    };

    // Cull with unjittered VP so TAA subpixel jitter doesn't flicker visibility
    const glm::mat4 viewProj = (ctx.temporal)
        ? ctx.temporal->viewProjUnjittered
        : (glm::perspective(glm::radians(ctx.camera->Zoom),
              targets.height > 0 ? float(targets.width) / float(targets.height) : 1.0f,
              0.1f, 100.0f) * ctx.camera->GetViewMatrix());
    const Frustum frustum = ExtractFrustum(viewProj);

    std::vector<DrawItem> items;
    items.reserve(scene.entities.size());
    for (Entity e : scene.entities) {
        if (!scene.HasMesh(e) || scene.HasLight(e) || !scene.HasMaterial(e)) continue;
        const auto& mat = scene.materials.at(e);
        if (mat.IsTransparent()) continue;
        AABB worldBounds = WorldMeshBounds(scene.meshes.at(e), scene.WorldMatrix(e));
        if (!FrustumIntersectsAABB(frustum, worldBounds)) continue;
        items.push_back({ e, mat.type, MaterialSortTex(mat) });
    }

    std::sort(items.begin(), items.end(), [](const DrawItem& a, const DrawItem& b) {
        if (a.matType != b.matType) return a.matType < b.matType;
        return a.sortKey < b.sortKey;
    });

    std::vector<Entity> toonEntities;
    int lastType = -1;
    Shader* current = nullptr;

    for (const DrawItem& item : items) {
        Entity e = item.e;
        const auto& mesh = scene.meshes.at(e);
        const auto& mat = scene.materials.at(e);

        if ((int)item.matType != lastType) {
            lastType = (int)item.matType;
            if (mat.type == PBR) current = ctx.shaders->pbr;
            else if (mat.type == TOON) current = ctx.shaders->toon;
            else current = ctx.shaders->blinnPhong;
            if (current) current->use();
        }
        if (!current) continue;

        if (mat.type == TOON && mat.toonOutlineWidth > 0.0f)
            toonEntities.push_back(e);

        current->setMat4("model", scene.WorldMatrix(e));
        if (mat.type == PBR) MaterialBinder::BindPBR(*current, mat);
        else if (mat.type == TOON) MaterialBinder::BindToon(*current, mat);
        else MaterialBinder::BindBlinnPhong(*current, mat);
        drawMesh(mesh, *current);
        RenderStats::AddDraw(MeshTriangleCount(mesh));
    }

    Shader* outline = ctx.shaders->outline;
    Shader* toon = ctx.shaders->toon;
    if (!outline || !toon || toonEntities.empty())
        return;

    for (Entity e : toonEntities) {
        const auto& mesh = scene.meshes.at(e);
        const auto& mat = scene.materials.at(e);
        glm::mat4 model = scene.WorldMatrix(e);

        glEnable(GL_STENCIL_TEST);
        glStencilMask(0xFF);
        glClear(GL_STENCIL_BUFFER_BIT);
        glStencilFunc(GL_ALWAYS, 1, 0xFF);
        glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glDepthMask(GL_FALSE);
        glDepthFunc(GL_LEQUAL);
        toon->use();
        toon->setMat4("model", model);
        MaterialBinder::BindToon(*toon, mat);
        drawMesh(mesh, *toon);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

        outline->use();
        outline->setMat4("model", model);
        outline->setVec3("outlineColor", mat.toonOutlineColor);
        outline->setFloat("outlineWidth", mat.toonOutlineWidth);

        glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
        glStencilMask(0x00);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glCullFace(GL_FRONT);
        drawMesh(mesh, *outline);
        glCullFace(GL_BACK);

        glStencilMask(0xFF);
        glDisable(GL_STENCIL_TEST);
        glDepthFunc(GL_LESS);
        glDepthMask(GL_TRUE);
    }
}
