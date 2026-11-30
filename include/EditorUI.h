#ifndef EDITOR_UI_H
#define EDITOR_UI_H

#include "Camera.h"
#include "Command.h"
#include "EditorGizmo.h"
#include "Renderer.h"
#include "Scene.h"

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include <string>
#include <unordered_map>
#include <vector>

struct EditorLayout {
    float leftPanelWidth = 320.0f;
    float rightPanelWidth = 380.0f;
    float menuBarHeight = 36.0f;
    float bottomPanelHeight = 220.0f;
    bool dockLayoutBuilt = false;
    bool resetDockLayout = false;

    // ImGui Viewport image bounds (screen space, top-left origin)
    float imageMinX = 0, imageMinY = 0, imageMaxX = 0, imageMaxY = 0;
    bool viewportHovered = false;
    bool viewportFocused = false;
    bool gizmoBusy = false; // gizmo hovered or dragging — block camera / pick
};

class EditorUI {
public:
    void Init(GLFWwindow* window);
    void Shutdown();
    void BeginFrame();
    void EndFrame(GLFWwindow* window);

    void DrawPanels(Scene& scene, GLFWwindow* window, EditorLayout& layout);
    void DrawViewport(Scene& scene, Renderer& renderer, Camera& camera, EditorLayout& layout);

    EditorGizmo& Gizmo() { return gizmo; }
    CommandHistory& History() { return history; }

private:
    EditorGizmo gizmo;
    CommandHistory history;

    bool showStats = true;
    bool showLog = false;

    // Undo bookkeeping for inspector / gizmo drags
    Transform dragStartTransform;
    bool dragTransformValid = false;
    bool prevGizmoActive = false;
    Transform gizmoStartTransform;

    // Project panel cache: the asset browser used to walk the directory and
    // look up every thumbnail once per frame, which cost several milliseconds.
    struct ProjectEntry {
        std::string name;
        std::string fullPath;
        bool isDirectory = false;
    };
    std::string projectCacheDir;
    std::vector<ProjectEntry> projectCacheEntries;
    double projectCacheTime = -1.0;
    std::unordered_map<std::string, unsigned int> thumbnailIds;
    std::unordered_map<std::string, double> thumbnailAttempts;

    // Async model load hand-off
    Entity pendingModelEntity = NullEntity;
    std::string pendingModelPath;
};

#endif
