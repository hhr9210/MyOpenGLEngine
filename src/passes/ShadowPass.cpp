#include "passes/ShadowPass.h"
#include "MeshData.h"
#include "RenderStats.h"
#include "TransformUtil.h"
#include "BoundsUtil.h"
#include "MaterialBinder.h"

#include <glad/glad.h>
#include <algorithm>
#include <string>
#include <vector>

void ShadowPass::UploadUniforms(Shader& s, const LightFrameData& lights, const FrameTargets& targets) {
    (void)lights;
    // CSM matrices live in ShadowBlock UBO; only bind the depth array sampler here.
    glActiveTexture(GL_TEXTURE0 + TexUnit::Shadow);
    glBindTexture(GL_TEXTURE_2D_ARRAY, targets.shadowMap);
    s.setInt("shadowMap", TexUnit::Shadow);
}

void ShadowPass::Execute(RenderContext& ctx) {
    auto& targets = *ctx.targets;
    auto& lights = *ctx.lights;
    Scene& scene = *ctx.scene;
    Shader& depth = *ctx.shaders->shadowDepth;

    if (!lights.hasDirectional) return;

    for (int u = 0; u <= TexUnit::Shadow; ++u) {
        glActiveTexture(GL_TEXTURE0 + u);
        glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    }
    glActiveTexture(GL_TEXTURE0);

    glViewport(0, 0, FrameTargets::ShadowSize, FrameTargets::ShadowSize);
    glBindFramebuffer(GL_FRAMEBUFFER, targets.shadowFBO);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);

    depth.use();

    struct Caster {
        Entity e;
        AABB bounds;
    };
    std::vector<Caster> casters;
    casters.reserve(scene.entities.size());
    for (Entity e : scene.entities) {
        if (!scene.HasMesh(e) || scene.HasLight(e)) continue;
        if (scene.HasMaterial(e) && scene.materials.at(e).IsTransparent())
            continue;
        casters.push_back({ e, WorldMeshBounds(scene.meshes.at(e), scene.WorldMatrix(e)) });
    }

    const int cascades = std::max(1, std::min(lights.cascadeCount, LightFrameData::MaxCascades));
    for (int layer = 0; layer < cascades; ++layer) {
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                                  targets.shadowMap, 0, layer);
        glClearDepth(1.0);
        glClear(GL_DEPTH_BUFFER_BIT);

        depth.setMat4("lightSpaceMatrix", lights.cascadeMatrices[layer]);
        const AABB& cascadeBox = lights.cascadeBounds[layer];

        for (const Caster& c : casters) {
            if (!c.bounds.Intersects(cascadeBox))
                continue;
            const auto& mesh = scene.meshes.at(c.e);
            depth.setMat4("model", scene.WorldMatrix(c.e));
            if (mesh.type == MeshType::Sphere) MeshData::renderSphere();
            else if (mesh.type == MeshType::Cube) MeshData::renderCube();
            else if (mesh.type == MeshType::Model && mesh.model) mesh.model->Draw(depth);
            RenderStats::AddDraw(mesh.type == MeshType::Sphere ? 64 * 64 * 2
                                 : mesh.type == MeshType::Cube ? 12
                                 : (mesh.model ? mesh.model->TriangleCount() : 0));
        }
    }

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    glBindTexture(GL_TEXTURE_2D_ARRAY, targets.shadowMap);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}
