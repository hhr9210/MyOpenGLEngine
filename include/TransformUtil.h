#ifndef TRANSFORM_UTIL_H
#define TRANSFORM_UTIL_H

#include "Components.h"

// Local model matrix (parent-relative). Prefer Scene::WorldMatrix for rendering.
inline const glm::mat4& TransformMatrix(const Transform& t) {
    return t.Matrix();
}

inline const glm::mat4& LocalMatrix(const Transform& t) {
    return t.Matrix();
}

#endif
