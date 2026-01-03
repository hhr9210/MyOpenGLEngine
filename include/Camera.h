#ifndef CAMERA_H
#define CAMERA_H

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "imgui.h"

enum Camera_Movement { FORWARD, BACKWARD, LEFT, RIGHT };

struct SceneRenderRect
{
    // OpenGL Viewport (Pixels, Bottom-Left origin)
    float renderXGL = 0.0f;
    float renderYGL = 0.0f;
    float renderWGL = 0.0f;
    float renderHGL = 0.0f;

    // Screen/ImGui Coordinates (Points, Top-Left origin)
    float screenX = 0.0f;
    float screenY = 0.0f;
    float screenW = 0.0f;
    float screenH = 0.0f;
};

class Camera {
public:
    glm::vec3 Position;
    glm::vec3 Front;
    glm::vec3 Up;
    glm::vec3 Right;
    glm::vec3 WorldUp;

    float Yaw;
    float Pitch;
    float MovementSpeed = 2.5f;
    float MouseSensitivity = 0.1f;
    float Zoom = 45.0f;

    // Input State
    bool firstMouse = true;
    float lastX = 0.0f;
    float lastY = 0.0f;

    Camera(glm::vec3 position = glm::vec3(0.0f, 0.0f, 3.0f), glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f), float yaw = -90.0f, float pitch = 0.0f);

    glm::mat4 GetViewMatrix() const;

    void ProcessKeyboard(Camera_Movement direction, float deltaTime);
    void ProcessMouseMovement(float xoffset, float yoffset, GLboolean constrainPitch = true);
    void ProcessMouseScroll(float yoffset);
    
    // Integrated Input Processing
    void ProcessInput(GLFWwindow* window, float deltaTime);
    void HandleMouseInput(float xpos, float ypos, bool constrainPitch = true);
    void ResetMouse() { firstMouse = true; }
    
    // Viewport Logic
    SceneRenderRect ComputeSceneRenderRect(GLFWwindow* window);
    
    // Static Helpers
    static bool WorldToSceneScreen(const glm::vec3& worldPos, const glm::mat4& view, const glm::mat4& projection, const SceneRenderRect& rect, ImVec2& outScreen);
    static glm::vec3 GetMouseRayDir(const ImVec2& mousePosScreen, GLFWwindow* window, const SceneRenderRect& rect, const glm::mat4& view, const glm::mat4& projection);
    static float DistancePointToSegment2D(const ImVec2& p, const ImVec2& a, const ImVec2& b);

private:
    void updateCameraVectors();
};
#endif
