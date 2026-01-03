#pragma once

#include <glm/glm.hpp>
#include <imgui.h>
#include "Camera.h"
#include "SceneObject.h"
#include "GlobalState.h"

class Gizmo {
public:
    Gizmo();
    ~Gizmo() = default;

    // Updates gizmo logic. Returns true if the gizmo is currently being dragged.
    // 'pendingPick' is a flag from the main loop indicating if a scene object pick is requested.
    // If the gizmo consumes the mouse click, it will set pendingPick to false.
    bool Update(GLFWwindow* window, const Camera& camera, const SceneRenderRect& sceneRect, 
                SceneObject& selectedObject, bool& pendingPick);

    // Renders the gizmo lines
    void Render(const Camera& camera, const SceneRenderRect& sceneRect, const SceneObject& selectedObject);

    // Processes keyboard shortcuts (R, T, Y)
    void ProcessInput(GLFWwindow* window);

    bool IsDragging() const { return gizmoDragging; }

private:
    enum GizmoAxis { AXIS_NONE = 0, AXIS_X = 1, AXIS_Y = 2, AXIS_Z = 3 };

    GizmoAxis gizmoActiveAxis = AXIS_NONE;
    bool gizmoDragging = false;
    
    // State at the start of a drag
    glm::vec3 gizmoStartPosition{0.0f};
    glm::vec3 gizmoStartRotation{0.0f};
    glm::vec3 gizmoStartScale{1.0f};
    glm::vec3 gizmoRotateStartVec{0.0f};
    ImVec2 gizmoStartMousePos{0.0f, 0.0f};

    // Helper data for drag calculation
    ImVec2 gizmoAxisDir2D{0.0f, 0.0f};
    float gizmoWorldPerPixel = 0.0f;
    glm::vec3 gizmoAxisDirWorld{0.0f};

    // Input state tracking for mode switching
    bool rPrev = false;
    bool tPrev = false;
    bool yPrev = false;
};
