#ifndef CSM_H
#define CSM_H

#include "RenderContext.h"
#include "Camera.h"
#include "Scene.h"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <array>
#include <limits>

namespace CSM {

inline std::array<glm::vec3, 8> FrustumCornersWorld(const glm::mat4& proj, const glm::mat4& view) {
    const glm::mat4 inv = glm::inverse(proj * view);
    std::array<glm::vec3, 8> corners{};
    int i = 0;
    for (int x = 0; x < 2; ++x)
        for (int y = 0; y < 2; ++y)
            for (int z = 0; z < 2; ++z) {
                const glm::vec4 pt = inv * glm::vec4(
                    2.0f * x - 1.0f,
                    2.0f * y - 1.0f,
                    2.0f * z - 1.0f,
                    1.0f);
                corners[i++] = glm::vec3(pt) / pt.w;
            }
    return corners;
}

inline void ComputeCascades(const Camera& camera, float aspect,
                            const glm::vec3& lightDir,
                            const SceneGlobals& globals,
                            LightFrameData& out) {
    const float camNear = 0.1f;
    const float camFar = std::max(1.0f, globals.csmMaxDistance);
    const int count = std::clamp(globals.csmCascades, 1, LightFrameData::MaxCascades);
    const float lambda = std::clamp(globals.csmLambda, 0.0f, 1.0f);

    out.cascadeCount = count;
    out.shadowBias = globals.csmBias;
    out.showCascades = globals.csmShowCascades;

    for (int i = 0; i < count; ++i) {
        const float p = float(i + 1) / float(count);
        const float logSplit = camNear * std::pow(camFar / camNear, p);
        const float uniSplit = camNear + (camFar - camNear) * p;
        out.cascadeSplits[i] = lambda * logSplit + (1.0f - lambda) * uniSplit;
    }
    for (int i = count; i < LightFrameData::MaxCascades; ++i)
        out.cascadeSplits[i] = camFar;

    glm::vec3 dir = glm::normalize(lightDir);
    glm::vec3 up(0.0f, 1.0f, 0.0f);
    if (std::abs(glm::dot(dir, up)) > 0.99f)
        up = glm::vec3(0.0f, 0.0f, 1.0f);

    const glm::mat4 camView = camera.GetViewMatrix();
    const float mapSize = float(FrameTargets::ShadowSize);
    aspect = std::max(aspect, 0.01f);

    float splitNear = camNear;
    for (int i = 0; i < count; ++i) {
        const float splitFar = out.cascadeSplits[i];
        const glm::mat4 cascadeProj = glm::perspective(
            glm::radians(camera.Zoom), aspect, splitNear, splitFar);
        const auto corners = FrustumCornersWorld(cascadeProj, camView);

        glm::vec3 center(0.0f);
        for (const auto& c : corners) center += c;
        center *= 0.125f;

        float radius = 0.0f;
        for (const auto& c : corners)
            radius = std::max(radius, glm::distance(c, center));
        radius = std::ceil(radius * 16.0f) / 16.0f;
        // Keep a generous minimum so tiny near-cascades still cover demo props
        radius = std::max(radius, 5.0f);

        // Snap center to shadow texel grid in light-oriented axes
        {
            glm::vec3 right = glm::cross(up, dir);
            if (glm::dot(right, right) < 1e-8f)
                right = glm::cross(glm::vec3(0, 0, 1), dir);
            right = glm::normalize(right);
            glm::vec3 lUp = glm::normalize(glm::cross(dir, right));
            const float texel = (radius * 2.0f) / mapSize;
            float x = std::floor(glm::dot(center, right) / texel) * texel;
            float y = std::floor(glm::dot(center, lUp) / texel) * texel;
            center = right * x + lUp * y + dir * glm::dot(center, dir);
        }

        // Build light AABB from frustum corners (LearnOpenGL-style), with
        // positive near/far measured from a light eye outside the sphere.
        const float lightDist = radius * 2.0f;
        const glm::mat4 lightView = glm::lookAt(center - dir * lightDist, center, up);

        float minX =  std::numeric_limits<float>::max();
        float maxX = -std::numeric_limits<float>::max();
        float minY =  std::numeric_limits<float>::max();
        float maxY = -std::numeric_limits<float>::max();
        float minZ =  std::numeric_limits<float>::max();
        float maxZ = -std::numeric_limits<float>::max();
        for (const auto& c : corners) {
            const glm::vec4 p = lightView * glm::vec4(c, 1.0f);
            minX = std::min(minX, p.x); maxX = std::max(maxX, p.x);
            minY = std::min(minY, p.y); maxY = std::max(maxY, p.y);
            minZ = std::min(minZ, p.z); maxZ = std::max(maxZ, p.z);
        }

        // Expand to at least the sphere extent around light-space origin
        minX = std::min(minX, -radius); maxX = std::max(maxX,  radius);
        minY = std::min(minY, -radius); maxY = std::max(maxY,  radius);

        // Convert light-view Z (negative in front) to positive ortho near/far
        // and pull near plane back for casters behind the camera slice.
        float nearPlane = std::max(0.1f, -maxZ);
        float farPlane  = std::max(nearPlane + 0.1f, -minZ);
        nearPlane = std::max(0.1f, nearPlane * 0.1f); // 10x pull-back
        farPlane  = std::max(farPlane, lightDist + radius);

        // Texel snap the ortho window (floor min, ceil max)
        {
            float uptX = (maxX - minX) / mapSize;
            float uptY = (maxY - minY) / mapSize;
            if (uptX > 1e-6f) {
                minX = std::floor(minX / uptX) * uptX;
                maxX = std::ceil (maxX / uptX) * uptX;
            }
            if (uptY > 1e-6f) {
                minY = std::floor(minY / uptY) * uptY;
                maxY = std::ceil (maxY / uptY) * uptY;
            }
        }

        if (maxX - minX < 1e-3f) { minX = -radius; maxX = radius; }
        if (maxY - minY < 1e-3f) { minY = -radius; maxY = radius; }

        const glm::mat4 lightProj = glm::ortho(minX, maxX, minY, maxY, nearPlane, farPlane);
        out.cascadeMatrices[i] = lightProj * lightView;
        out.cascadeBounds[i] = WorldBoundsFromLightMatrix(out.cascadeMatrices[i]);
        out.cascadeBounds[i].Pad(0.5f); // small slack against numerical edge misses
        splitNear = splitFar;
    }

    for (int i = count; i < LightFrameData::MaxCascades; ++i) {
        out.cascadeMatrices[i] = out.cascadeMatrices[std::max(0, count - 1)];
        out.cascadeBounds[i] = out.cascadeBounds[std::max(0, count - 1)];
    }

    out.lightSpaceMatrix = out.cascadeMatrices[0];
}

} // namespace CSM

#endif

