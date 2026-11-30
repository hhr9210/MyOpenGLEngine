#ifndef PICKING_H
#define PICKING_H

#include "Scene.h"
#include "Camera.h"
#include "TransformUtil.h"
#include "BoundsUtil.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <limits>
#include <algorithm>
#include <cmath>

namespace Picking {

struct Ray {
    glm::vec3 origin;
    glm::vec3 dir;
};

inline Ray ScreenToRay(float mx, float my, float imageMinX, float imageMinY,
                       float imageMaxX, float imageMaxY,
                       const Camera& camera, float aspect) {
    float u = (mx - imageMinX) / std::max(imageMaxX - imageMinX, 1.0f);
    float v = (my - imageMinY) / std::max(imageMaxY - imageMinY, 1.0f);
    float ndcX = u * 2.0f - 1.0f;
    float ndcY = 1.0f - v * 2.0f;

    glm::mat4 proj = glm::perspective(glm::radians(camera.Zoom), aspect, 0.1f, 100.0f);
    glm::mat4 view = camera.GetViewMatrix();
    glm::mat4 inv = glm::inverse(proj * view);

    glm::vec4 nearP = inv * glm::vec4(ndcX, ndcY, -1.0f, 1.0f);
    glm::vec4 farP  = inv * glm::vec4(ndcX, ndcY,  1.0f, 1.0f);
    nearP /= nearP.w;
    farP  /= farP.w;

    Ray r;
    r.origin = glm::vec3(nearP);
    r.dir = glm::normalize(glm::vec3(farP - nearP));
    return r;
}

inline bool IntersectSphere(const Ray& ray, const glm::vec3& center, float radius, float& tHit) {
    glm::vec3 oc = ray.origin - center;
    float b = glm::dot(oc, ray.dir);
    float c = glm::dot(oc, oc) - radius * radius;
    float disc = b * b - c;
    if (disc < 0.0f) return false;
    float s = std::sqrt(disc);
    float t0 = -b - s;
    float t1 = -b + s;
    float t = (t0 > 0.001f) ? t0 : t1;
    if (t < 0.001f) return false;
    tHit = t;
    return true;
}

inline bool IntersectAABB(const Ray& ray, const glm::vec3& bmin, const glm::vec3& bmax, float& tHit) {
    float tmin = 0.001f;
    float tmax = 1e30f;
    for (int i = 0; i < 3; ++i) {
        float o = ray.origin[i];
        float d = ray.dir[i];
        float invD = 1.0f / ((std::abs(d) < 1e-8f) ? (d >= 0 ? 1e-8f : -1e-8f) : d);
        float t0 = (bmin[i] - o) * invD;
        float t1 = (bmax[i] - o) * invD;
        if (invD < 0.0f) std::swap(t0, t1);
        tmin = t0 > tmin ? t0 : tmin;
        tmax = t1 < tmax ? t1 : tmax;
        if (tmax < tmin) return false;
    }
    tHit = tmin;
    return true;
}

inline bool EntityHit(Scene& scene, Entity e, const Ray& ray, float& tHit) {
    if (!scene.Valid(e)) return false;
    if (!scene.HasMesh(e) && !scene.HasLight(e)) return false; // empty hierarchy nodes

    glm::mat4 model = scene.WorldMatrix(e);
    glm::vec3 worldPos = glm::vec3(model[3]);
    // Approximate world scale from matrix columns
    float sx = glm::length(glm::vec3(model[0]));
    float sy = glm::length(glm::vec3(model[1]));
    float sz = glm::length(glm::vec3(model[2]));

    if (scene.HasLight(e)) {
        const auto& L = scene.lights.at(e);
        if (L.type == LightType::Directional) return false;
        return IntersectSphere(ray, worldPos, 0.35f, tHit);
    }

    const auto& mesh = scene.meshes.at(e);
    if (mesh.type == MeshType::Sphere) {
        float radius = std::max({ sx, sy, sz });
        return IntersectSphere(ray, worldPos, radius, tHit);
    }

    if (mesh.type == MeshType::Model) {
        // Use the bounds measured when the model was loaded instead of assuming
        // a unit box, otherwise picking drifts on any non-normalised mesh.
        AABB world = WorldMeshBounds(mesh, model);
        return IntersectAABB(ray, world.min, world.max, tHit) && tHit > 0.001f;
    }

    glm::mat4 invModel = glm::inverse(model);
    Ray local;
    local.origin = glm::vec3(invModel * glm::vec4(ray.origin, 1.0f));
    local.dir = glm::normalize(glm::vec3(invModel * glm::vec4(ray.dir, 0.0f)));

    float tLocal = 0.0f;
    if (!IntersectAABB(local, glm::vec3(-1.0f), glm::vec3(1.0f), tLocal)) return false;
    glm::vec3 localHit = local.origin + local.dir * tLocal;
    glm::vec3 worldHit = glm::vec3(model * glm::vec4(localHit, 1.0f));
    tHit = glm::length(worldHit - ray.origin);
    return tHit > 0.001f;
}

inline Entity PickEntity(Scene& scene, const Ray& ray) {
    Entity best = NullEntity;
    float bestT = std::numeric_limits<float>::max();
    for (Entity e : scene.entities) {
        float t = 0.0f;
        if (EntityHit(scene, e, ray, t) && t < bestT) {
            bestT = t;
            best = e;
        }
    }
    return best;
}

} // namespace Picking

#endif
