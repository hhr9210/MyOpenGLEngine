#ifndef BOUNDS_UTIL_H
#define BOUNDS_UTIL_H

#include "Components.h"
#include "TransformUtil.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

struct AABB {
    glm::vec3 min{0.0f};
    glm::vec3 max{0.0f};

    bool Valid() const {
        return min.x <= max.x && min.y <= max.y && min.z <= max.z;
    }

    bool Intersects(const AABB& o) const {
        return min.x <= o.max.x && max.x >= o.min.x
            && min.y <= o.max.y && max.y >= o.min.y
            && min.z <= o.max.z && max.z >= o.min.z;
    }

    void Expand(const glm::vec3& p) {
        min = glm::min(min, p);
        max = glm::max(max, p);
    }

    void Expand(const AABB& o) {
        min = glm::min(min, o.min);
        max = glm::max(max, o.max);
    }

    void Pad(float amount) {
        min -= glm::vec3(amount);
        max += glm::vec3(amount);
    }
};

inline AABB MakeAABB(const glm::vec3& a, const glm::vec3& b) {
    return AABB{ glm::min(a, b), glm::max(a, b) };
}

// Local-space mesh bounds. Built-ins match MeshData (cube/sphere in [-1,1]).
// External models use bounds measured at load time; fall back to a generous
// box so we never drop shadow casters for an unloaded model.
inline AABB LocalMeshBounds(const MeshComponent& mesh) {
    if (mesh.type == MeshType::Sphere || mesh.type == MeshType::Cube)
        return MakeAABB(glm::vec3(-1.0f), glm::vec3(1.0f));
    AABB box = MakeAABB(mesh.boundsMin, mesh.boundsMax);
    if (box.Valid() && glm::length(box.max - box.min) > 1e-4f)
        return box;
    return MakeAABB(glm::vec3(-2.0f), glm::vec3(2.0f));
}

inline AABB TransformAABB(const AABB& local, const glm::mat4& m) {
    const glm::vec3 corners[8] = {
        { local.min.x, local.min.y, local.min.z },
        { local.max.x, local.min.y, local.min.z },
        { local.min.x, local.max.y, local.min.z },
        { local.max.x, local.max.y, local.min.z },
        { local.min.x, local.min.y, local.max.z },
        { local.max.x, local.min.y, local.max.z },
        { local.min.x, local.max.y, local.max.z },
        { local.max.x, local.max.y, local.max.z },
    };
    AABB out;
    bool first = true;
    for (const glm::vec3& c : corners) {
        glm::vec3 w = glm::vec3(m * glm::vec4(c, 1.0f));
        if (first) {
            out.min = out.max = w;
            first = false;
        } else {
            out.Expand(w);
        }
    }
    return out;
}

inline AABB WorldMeshBounds(const MeshComponent& mesh, const Transform& t) {
    return TransformAABB(LocalMeshBounds(mesh), TransformMatrix(t));
}

inline AABB WorldMeshBounds(const MeshComponent& mesh, const glm::mat4& world) {
    return TransformAABB(LocalMeshBounds(mesh), world);
}

// World AABB of a light-space ortho volume (NDC cube via inverse light VP).
inline AABB WorldBoundsFromLightMatrix(const glm::mat4& lightVP) {
    const glm::mat4 inv = glm::inverse(lightVP);
    AABB out;
    bool first = true;
    for (int x = 0; x < 2; ++x)
        for (int y = 0; y < 2; ++y)
            for (int z = 0; z < 2; ++z) {
                glm::vec4 p = inv * glm::vec4(
                    2.0f * x - 1.0f,
                    2.0f * y - 1.0f,
                    2.0f * z - 1.0f,
                    1.0f);
                glm::vec3 w = glm::vec3(p) / p.w;
                if (first) {
                    out.min = out.max = w;
                    first = false;
                } else {
                    out.Expand(w);
                }
            }
    return out;
}

// Camera view-projection frustum (world space). Plane: ax+by+cz+d >= 0 is inside.
struct Frustum {
    glm::vec4 planes[6]{};
};

inline Frustum ExtractFrustum(const glm::mat4& viewProj) {
    Frustum f;
    // Gribb/Hartmann — glm columns
    f.planes[0] = viewProj[3] + viewProj[0]; // left
    f.planes[1] = viewProj[3] - viewProj[0]; // right
    f.planes[2] = viewProj[3] + viewProj[1]; // bottom
    f.planes[3] = viewProj[3] - viewProj[1]; // top
    f.planes[4] = viewProj[3] + viewProj[2]; // near
    f.planes[5] = viewProj[3] - viewProj[2]; // far
    for (glm::vec4& p : f.planes) {
        float len = glm::length(glm::vec3(p));
        if (len > 1e-8f)
            p /= len;
    }
    return f;
}

// True if AABB is inside or intersects the frustum (conservative — may keep edge cases).
inline bool FrustumIntersectsAABB(const Frustum& f, const AABB& box) {
    for (const glm::vec4& plane : f.planes) {
        const glm::vec3 n(plane);
        // Positive vertex: AABB corner farthest along plane normal
        glm::vec3 positive(
            n.x >= 0.0f ? box.max.x : box.min.x,
            n.y >= 0.0f ? box.max.y : box.min.y,
            n.z >= 0.0f ? box.max.z : box.min.z);
        if (glm::dot(n, positive) + plane.w < 0.0f)
            return false;
    }
    return true;
}

#endif
