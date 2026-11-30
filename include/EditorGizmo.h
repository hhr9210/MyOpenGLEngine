#ifndef EDITOR_GIZMO_H
#define EDITOR_GIZMO_H

#include "Components.h"
#include "Scene.h"
#include "Camera.h"
#include <imgui.h>
#include <glm/glm.hpp>

enum class GizmoMode {
    Translate = 0,
    Rotate = 1,
    Scale = 2
};

class EditorGizmo {
public:
    GizmoMode mode = GizmoMode::Translate;
    bool hovered = false;   // mouse over a handle
    bool active = false;    // currently dragging

    // Draw toolbar at viewport top-left (screen coords). Returns true if UI captured click.
    bool DrawToolbar(ImVec2 viewportMin, bool allowHotkeys);

    // Draw & manipulate gizmo (world-space translate; local rotate/scale).
    // Returns true if transform was modified this frame.
    bool Manipulate(Scene& scene, Entity e, const Camera& camera, float aspect,
                    ImVec2 imageMin, ImVec2 imageMax);

private:
    int activeAxis = -1; // 0=X 1=Y 2=Z, 3=uniform(scale)
    glm::vec3 dragStartPos{0};
    glm::vec3 dragStartScale{1};
    glm::vec3 dragStartRot{0};
    float dragStartAngle = 0.0f;
    float dragStartAxisT = 0.0f; // translate: axis projection at mouse-down
    ImVec2 dragStartMouse{0, 0};

    bool WorldToScreen(const glm::vec3& world, const glm::mat4& vp,
                       ImVec2 imageMin, ImVec2 imageMax, ImVec2& out) const;
    float AxisLength(const Camera& camera, const glm::vec3& origin) const;
};

#endif
