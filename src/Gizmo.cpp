#include "Gizmo.h"
#include <iostream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

Gizmo::Gizmo() {
    // Initialize default values if needed
}

void Gizmo::ProcessInput(GLFWwindow* window) {
    ImGuiIO& io = ImGui::GetIO();
    if (!io.WantCaptureKeyboard) {
        bool rDown = glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS;
        bool tDown = glfwGetKey(window, GLFW_KEY_T) == GLFW_PRESS;
        bool yDown = glfwGetKey(window, GLFW_KEY_Y) == GLFW_PRESS;
        
        if (rDown && !rPrev) g_GizmoMode = GIZMO_TRANSLATE;
        if (tDown && !tPrev) g_GizmoMode = GIZMO_ROTATE;
        if (yDown && !yPrev) g_GizmoMode = GIZMO_SCALE;
        
        rPrev = rDown;
        tPrev = tDown;
        yPrev = yDown;
    }
}

bool Gizmo::Update(GLFWwindow* window, const Camera& camera, const SceneRenderRect& sceneRect, 
                  SceneObject& sel, bool& pendingPick) {
    
    if (!g_GizmoEnabled) return false;
    if (sel.type == POINT_LIGHT || sel.type == DIRECTIONAL_LIGHT) return false;

    ImGuiIO& io = ImGui::GetIO();
    glm::mat4 view = camera.GetViewMatrix();
    // Recompute projection based on camera zoom and scene aspect ratio
    // Note: Assuming aspect ratio 1920/1080 as in main.cpp, but ideally should match sceneRect
    // However, main.cpp uses hardcoded 1920.0f / 1080.0f
    const float sceneAspect = 1920.0f / 1080.0f; 
    glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), sceneAspect, 0.1f, 100.0f);

    glm::vec3 origin = sel.position;
    float distToCam = glm::length(camera.Position - origin);
    float axisLen = glm::clamp(distToCam * 0.25f, 0.5f, 5.0f);

    glm::vec3 axisDirs[3] = { glm::vec3(1,0,0), glm::vec3(0,1,0), glm::vec3(0,0,1) };
    ImVec2 axisA[3], axisB[3];
    bool axisVisible[3] = { false, false, false };
    
    for (int i = 0; i < 3; ++i) {
        axisVisible[i] = Camera::WorldToSceneScreen(origin, view, projection, sceneRect, axisA[i]) &&
                         Camera::WorldToSceneScreen(origin + axisDirs[i] * axisLen, view, projection, sceneRect, axisB[i]);
    }

    // Check for clicks on gizmo axes
    if (!io.WantCaptureMouse && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        ImVec2 mp = ImGui::GetMousePos();
        float bestDist = 1e9f;
        GizmoAxis bestAxis = AXIS_NONE;
        
        for (int i = 0; i < 3; ++i) {
            if (!axisVisible[i]) continue;
            float d = Camera::DistancePointToSegment2D(mp, axisA[i], axisB[i]);
            if (d < bestDist) {
                bestDist = d;
                bestAxis = (i == 0) ? AXIS_X : (i == 1) ? AXIS_Y : AXIS_Z;
            }
        }

        if (bestDist < 20.0f) {
            pendingPick = false; // Cancel object picking
            gizmoActiveAxis = bestAxis;
            gizmoDragging = true;
            gizmoStartPosition = sel.position;
            gizmoStartRotation = sel.rotation;
            gizmoStartScale = sel.scale;
            gizmoStartMousePos = mp;

            glm::vec3 axisDir = (gizmoActiveAxis == AXIS_X) ? axisDirs[0] : (gizmoActiveAxis == AXIS_Y) ? axisDirs[1] : axisDirs[2];
            gizmoAxisDirWorld = axisDir;
            int axisIdx = (gizmoActiveAxis == AXIS_X) ? 0 : (gizmoActiveAxis == AXIS_Y) ? 1 : 2;
            ImVec2 a = axisA[axisIdx];
            ImVec2 b = axisB[axisIdx];
            float dx = b.x - a.x;
            float dy = b.y - a.y;
            float pixelLen = sqrtf(dx * dx + dy * dy);
            
            if (pixelLen > 1e-3f) {
                gizmoAxisDir2D = ImVec2(dx / pixelLen, dy / pixelLen);
                float wpp = axisLen / pixelLen;
                gizmoWorldPerPixel = glm::clamp(wpp, 0.0001f, 0.05f);
            }
            else {
                gizmoAxisDir2D = ImVec2(0.0f, 0.0f);
                gizmoWorldPerPixel = 0.0f;
            }

            if (g_GizmoMode == GIZMO_ROTATE) {
                glm::vec3 rayDir = Camera::GetMouseRayDir(mp, window, sceneRect, view, projection);
                float nDotR = glm::dot(axisDir, rayDir);
                if (fabsf(nDotR) > 1e-6f) {
                    float t = glm::dot(axisDir, (origin - camera.Position)) / nDotR;
                    glm::vec3 hit = camera.Position + rayDir * t;
                    glm::vec3 v = hit - origin;
                    v -= axisDir * glm::dot(v, axisDir);
                    if (glm::length(v) > 1e-6f) gizmoRotateStartVec = glm::normalize(v);
                }
            }
        }
    }

    // Handle Dragging
    if (gizmoDragging && gizmoActiveAxis != AXIS_NONE) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left) && !io.WantCaptureMouse) {
            ImVec2 mp = ImGui::GetMousePos();
            glm::vec3 axisDir = (gizmoActiveAxis == AXIS_X) ? axisDirs[0] : (gizmoActiveAxis == AXIS_Y) ? axisDirs[1] : axisDirs[2];

            if (g_GizmoMode == GIZMO_TRANSLATE || g_GizmoMode == GIZMO_SCALE) {
                ImVec2 deltaMouse(mp.x - gizmoStartMousePos.x, mp.y - gizmoStartMousePos.y);
                float deltaPixels = deltaMouse.x * gizmoAxisDir2D.x + deltaMouse.y * gizmoAxisDir2D.y;
                float deltaWorld = deltaPixels * gizmoWorldPerPixel;

                if (g_GizmoMode == GIZMO_TRANSLATE) {
                    sel.position = gizmoStartPosition + axisDir * deltaWorld;
                }
                else {
                    glm::vec3 newScale = gizmoStartScale;
                    if (gizmoActiveAxis == AXIS_X) newScale.x = glm::max(0.01f, gizmoStartScale.x + deltaWorld);
                    if (gizmoActiveAxis == AXIS_Y) newScale.y = glm::max(0.01f, gizmoStartScale.y + deltaWorld);
                    if (gizmoActiveAxis == AXIS_Z) newScale.z = glm::max(0.01f, gizmoStartScale.z + deltaWorld);
                    sel.scale = newScale;
                }
            }
            else if (g_GizmoMode == GIZMO_ROTATE) {
                glm::vec3 rayDir = Camera::GetMouseRayDir(mp, window, sceneRect, view, projection);
                float nDotR = glm::dot(axisDir, rayDir);
                if (fabsf(nDotR) > 1e-6f && glm::length(gizmoRotateStartVec) > 1e-6f) {
                    float t = glm::dot(axisDir, (origin - camera.Position)) / nDotR;
                    glm::vec3 hit = camera.Position + rayDir * t;
                    glm::vec3 v = hit - origin;
                    v -= axisDir * glm::dot(v, axisDir);
                    if (glm::length(v) > 1e-6f) {
                        glm::vec3 curVec = glm::normalize(v);
                        float sinA = glm::dot(axisDir, glm::cross(gizmoRotateStartVec, curVec));
                        float cosA = glm::dot(gizmoRotateStartVec, curVec);
                        float angleRad = atan2f(sinA, cosA);
                        float angleDeg = glm::degrees(angleRad);

                        glm::vec3 newRot = gizmoStartRotation;
                        if (gizmoActiveAxis == AXIS_X) newRot.x = gizmoStartRotation.x + angleDeg;
                        if (gizmoActiveAxis == AXIS_Y) newRot.y = gizmoStartRotation.y + angleDeg;
                        if (gizmoActiveAxis == AXIS_Z) newRot.z = gizmoStartRotation.z + angleDeg;
                        sel.rotation = newRot;
                    }
                }
            }
        }
        else {
            gizmoDragging = false;
            gizmoActiveAxis = AXIS_NONE;
            gizmoRotateStartVec = glm::vec3(0.0f);
        }
    }

    return gizmoDragging;
}

void Gizmo::Render(const Camera& camera, const SceneRenderRect& sceneRect, const SceneObject& sel) {
    if (!g_GizmoEnabled) return;
    if (sel.type == POINT_LIGHT || sel.type == DIRECTIONAL_LIGHT) return;

    glm::mat4 view = camera.GetViewMatrix();
    const float sceneAspect = 1920.0f / 1080.0f; 
    glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), sceneAspect, 0.1f, 100.0f);

    glm::vec3 origin = sel.position;
    float distToCam = glm::length(camera.Position - origin);
    float axisLen = glm::clamp(distToCam * 0.25f, 0.5f, 5.0f);

    glm::vec3 xEnd = origin + glm::vec3(1, 0, 0) * axisLen;
    glm::vec3 yEnd = origin + glm::vec3(0, 1, 0) * axisLen;
    glm::vec3 zEnd = origin + glm::vec3(0, 0, 1) * axisLen;

    glm::vec3 colX = (gizmoActiveAxis == AXIS_X) ? glm::vec3(1.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.2f, 0.2f);
    glm::vec3 colY = (gizmoActiveAxis == AXIS_Y) ? glm::vec3(1.0f, 1.0f, 0.0f) : glm::vec3(0.2f, 1.0f, 0.2f);
    glm::vec3 colZ = (gizmoActiveAxis == AXIS_Z) ? glm::vec3(1.0f, 1.0f, 0.0f) : glm::vec3(0.2f, 0.4f, 1.0f);

    {
        const float gizmoThickness = 8.0f;
        // Use BackgroundDrawList so it is drawn BEHIND ImGui windows (Inspector/Hierarchy)
        // but ON TOP of the 3D scene (since ImGui is rendered after the main scene pass).
        ImDrawList* gizmoDrawList = ImGui::GetBackgroundDrawList();
        
        ImVec2 a, b;
        if (Camera::WorldToSceneScreen(origin, view, projection, sceneRect, a) && Camera::WorldToSceneScreen(xEnd, view, projection, sceneRect, b)) {
            gizmoDrawList->AddLine(a, b, ImColor(colX.x, colX.y, colX.z, 1.0f), gizmoThickness);
        }
        if (Camera::WorldToSceneScreen(origin, view, projection, sceneRect, a) && Camera::WorldToSceneScreen(yEnd, view, projection, sceneRect, b)) {
            gizmoDrawList->AddLine(a, b, ImColor(colY.x, colY.y, colY.z, 1.0f), gizmoThickness);
        }
        if (Camera::WorldToSceneScreen(origin, view, projection, sceneRect, a) && Camera::WorldToSceneScreen(zEnd, view, projection, sceneRect, b)) {
            gizmoDrawList->AddLine(a, b, ImColor(colZ.x, colZ.y, colZ.z, 1.0f), gizmoThickness);
        }
    }
}
