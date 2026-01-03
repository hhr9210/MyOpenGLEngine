#include "../include/Camera.h"
#include "imgui.h"
#include <iostream>

//设置初始位置，y轴，俯仰角，偏航角
Camera::Camera(glm::vec3 position, glm::vec3 up, float yaw, float pitch)
    : Front(glm::vec3(0.0f, 0.0f, -1.0f)), Position(position), WorldUp(up), Yaw(yaw), Pitch(pitch) {
    updateCameraVectors();
}

glm::mat4 Camera::GetViewMatrix() const {
    return glm::lookAt(Position, Position + Front, Up);
}

void Camera::ProcessKeyboard(Camera_Movement direction, float deltaTime) {
    float velocity = MovementSpeed * deltaTime;
    if (direction == FORWARD)  Position += Front * velocity;
    if (direction == BACKWARD) Position -= Front * velocity;
    if (direction == LEFT)     Position -= Right * velocity;
    if (direction == RIGHT)    Position += Right * velocity;
}

void Camera::ProcessMouseMovement(float xoffset, float yoffset, GLboolean constrainPitch) {
    xoffset *= MouseSensitivity;
    yoffset *= MouseSensitivity;
    Yaw   += xoffset;
    Pitch += yoffset;
    if (constrainPitch) {
        if (Pitch > 89.0f)  Pitch = 89.0f;
        if (Pitch < -89.0f) Pitch = -89.0f;
    }
    updateCameraVectors();
}

void Camera::ProcessMouseScroll(float yoffset)
{
    // Modify: Change Position instead of Zoom (FOV)
    // 滚轮向上(yoffset > 0) -> 向前移动 -> 靠近物体
    // 滚轮向下(yoffset < 0) -> 向后移动 -> 远离物体
    float scrollSpeed = 0.5f; // Reduced speed for smoother control
    Position += Front * (float)yoffset * scrollSpeed;
}

void Camera::ProcessInput(GLFWwindow* window, float deltaTime) {
    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS)
    {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            ProcessKeyboard(FORWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            ProcessKeyboard(BACKWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            ProcessKeyboard(LEFT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            ProcessKeyboard(RIGHT, deltaTime);
    }
}

void Camera::HandleMouseInput(float xpos, float ypos, bool constrainPitch) {
    if (firstMouse)
    {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // reversed since y-coordinates go from bottom to top
    lastX = xpos;
    lastY = ypos;

    // Only process mouse movement if Right Mouse Button is pressed (consistent with ProcessInput)
    // Actually, usually mouse look is active when cursor is disabled.
    // In GlobalController.cpp: 
    // if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) != GLFW_PRESS) { ... return; }
    // So we should assume the caller checks this or we check it here?
    // HandleMouseInput is just processing the values. The caller (callback) usually decides policy.
    // However, logic in GlobalController was: check RMB -> disable cursor -> process.
    // I'll assume caller handles the "enabled/disabled" check, or I can check it here if I had window.
    // But this function doesn't take window.
    // Let's assume the callback in main/GlobalController only calls this when appropriate, 
    // OR we always update lastX/lastY but only ProcessMouseMovement if RMB is down?
    // No, if cursor is normal (UI mode), we shouldn't rotate camera.
    // I will call ProcessMouseMovement unconditionally here, and let the caller decide when to call HandleMouseInput.
    
    ProcessMouseMovement(xoffset, yoffset, constrainPitch);
}


//角度转弧度，更新相机向量
void Camera::updateCameraVectors() {
    glm::vec3 front;
    front.x = cos(glm::radians(Yaw)) * cos(glm::radians(Pitch));
    front.y = sin(glm::radians(Pitch));
    front.z = sin(glm::radians(Yaw)) * cos(glm::radians(Pitch));
    Front = glm::normalize(front);
    Right = glm::normalize(glm::cross(Front, WorldUp));
    Up    = glm::normalize(glm::cross(Right, Front));
}

SceneRenderRect Camera::ComputeSceneRenderRect(GLFWwindow* window)
{
    const float leftPanelWidth = 250.0f;
    const float rightPanelWidth = 300.0f;
    const float menuBarHeight = 30.0f;

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImVec2 workPos = viewport->WorkPos; // Points
    ImVec2 workSize = viewport->WorkSize; // Points
    float bottomPanelHeight = workSize.y * 0.25f;
    float mainAreaHeight = workSize.y - menuBarHeight - bottomPanelHeight;

    // Available area in ImGui Points
    float availX = workPos.x + leftPanelWidth;
    float availY = workPos.y + menuBarHeight;
    float availW = workSize.x - leftPanelWidth - rightPanelWidth;
    float availH = mainAreaHeight;

    float targetAspect = 1920.0f / 1080.0f;
    float currentAspect = availW / availH;

    SceneRenderRect rect;

    // 1. Calculate Screen/ImGui Rect (Points, Top-Left)
    if (currentAspect > targetAspect) {
        rect.screenH = availH;
        rect.screenW = rect.screenH * targetAspect;
        rect.screenX = availX + (availW - rect.screenW) * 0.5f;
        rect.screenY = availY;
    }
    else {
        rect.screenW = availW;
        rect.screenH = rect.screenW / targetAspect;
        rect.screenX = availX;
        rect.screenY = availY + (availH - rect.screenH) * 0.5f;
    }

    // 2. Calculate OpenGL Rect (Pixels, Bottom-Left)
    int winW, winH;
    glfwGetFramebufferSize(window, &winW, &winH);
    
    // Calculate DPI Scale (Pixels / Points)
    float scaleX = (float)winW / viewport->Size.x;
    float scaleY = (float)winH / viewport->Size.y;

    rect.renderWGL = rect.screenW * scaleX;
    rect.renderHGL = rect.screenH * scaleY;
    rect.renderXGL = rect.screenX * scaleX;
    
    // GL Y is from Bottom. Screen Y is from Top.
    float distFromBottomPoints = viewport->Size.y - (rect.screenY + rect.screenH);
    rect.renderYGL = distFromBottomPoints * scaleY;

    return rect;
}

bool Camera::WorldToSceneScreen(const glm::vec3& worldPos, const glm::mat4& view, const glm::mat4& projection, const SceneRenderRect& rect, ImVec2& outScreen)
{
    glm::vec4 clip = projection * view * glm::vec4(worldPos, 1.0f);
    if (clip.w <= 0.0f) return false;
    glm::vec3 ndc = glm::vec3(clip) / clip.w;
    
    float u = ndc.x * 0.5f + 0.5f;
    float v = ndc.y * 0.5f + 0.5f; // 0 (bottom) to 1 (top)

    float sx = rect.screenX + u * rect.screenW;
    float sy = rect.screenY + (1.0f - v) * rect.screenH; // Flip Y for ImGui (Top-Left 0,0)

    outScreen = ImVec2(sx, sy);
    return true;
}

glm::vec3 Camera::GetMouseRayDir(const ImVec2& mousePosScreen, GLFWwindow* window, const SceneRenderRect& rect, const glm::mat4& view, const glm::mat4& projection)
{
    float u = (mousePosScreen.x - rect.screenX) / rect.screenW;
    float v = (mousePosScreen.y - rect.screenY) / rect.screenH;
    
    float x = u * 2.0f - 1.0f;
    float y = (1.0f - v) * 2.0f - 1.0f; // Flip Y back to GL (Up is +)

    glm::mat4 invVP = glm::inverse(projection * view);
    glm::vec4 nearClip(x, y, -1.0f, 1.0f);
    glm::vec4 farClip(x, y, 1.0f, 1.0f);
    glm::vec4 nearWorld = invVP * nearClip;
    glm::vec4 farWorld = invVP * farClip;
    nearWorld /= nearWorld.w;
    farWorld /= farWorld.w;
    glm::vec3 dir = glm::normalize(glm::vec3(farWorld - nearWorld));
    return dir;
}

float Camera::DistancePointToSegment2D(const ImVec2& p, const ImVec2& a, const ImVec2& b)
{
    float abx = b.x - a.x;
    float aby = b.y - a.y;
    float apx = p.x - a.x;
    float apy = p.y - a.y;
    float abLen2 = abx * abx + aby * aby;
    if (abLen2 <= 1e-6f) {
        float dx = p.x - a.x;
        float dy = p.y - a.y;
        return sqrtf(dx * dx + dy * dy);
    }
    float t = (apx * abx + apy * aby) / abLen2;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float cx = a.x + abx * t;
    float cy = a.y + aby * t;
    float dx = p.x - cx;
    float dy = p.y - cy;
    return sqrtf(dx * dx + dy * dy);
}
