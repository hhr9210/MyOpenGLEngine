#ifndef CAMERA_H
#define CAMERA_H

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

enum Camera_Movement { FORWARD, BACKWARD, LEFT, RIGHT };

class Camera {
public:
    glm::vec3 Position;
    glm::vec3 Target{0.0f}; // orbit pivot
    glm::vec3 Front;
    glm::vec3 Up;
    glm::vec3 Right;
    glm::vec3 WorldUp;

    float Yaw;
    float Pitch;
    float MovementSpeed = 2.5f;
    float MouseSensitivity = 0.1f;
    float Zoom = 45.0f;

    Camera(glm::vec3 position = glm::vec3(0.0f, 0.0f, 3.0f), glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f), float yaw = -90.0f, float pitch = 0.0f) 
        : Front(glm::vec3(0.0f, 0.0f, -1.0f)), Position(position), WorldUp(up), Yaw(yaw), Pitch(pitch) {
        updateCameraVectors();
    }

    glm::mat4 GetViewMatrix() const {
        return glm::lookAt(Position, Position + Front, Up);
    }

    void ProcessKeyboard(Camera_Movement direction, float deltaTime) {
        float velocity = MovementSpeed * deltaTime;
        glm::vec3 delta(0.0f);
        if (direction == FORWARD)  delta = Front * velocity;
        if (direction == BACKWARD) delta = -Front * velocity;
        if (direction == LEFT)     delta = -Right * velocity;
        if (direction == RIGHT)    delta = Right * velocity;
        // Fly mode moves the orbit pivot with the camera so orbiting stays sane.
        Position += delta;
        Target += delta;
    }

    // ---- Editor camera controls (orbit around Target) ----

    void Orbit(float dxPixels, float dyPixels) {
        constexpr float kOrbitSpeed = 0.3f; // degrees per pixel
        float distance = glm::max(glm::length(Position - Target), 0.05f);
        Yaw   += dxPixels * kOrbitSpeed;
        Pitch += dyPixels * kOrbitSpeed;
        Pitch = std::clamp(Pitch, -89.0f, 89.0f);
        updateCameraVectors();
        Position = Target - Front * distance;
    }

    void Pan(float dxPixels, float dyPixels) {
        float distance = glm::max(glm::length(Position - Target), 0.05f);
        float scale = distance * 0.0015f;
        glm::vec3 delta = Right * (-dxPixels * scale) + Up * (dyPixels * scale);
        Target += delta;
        Position += delta;
    }

    void Dolly(float yoffset) {
        float distance = glm::max(glm::length(Position - Target), 0.05f);
        distance *= std::pow(0.9f, yoffset);
        distance = std::clamp(distance, 0.1f, 500.0f);
        Position = Target - Front * distance;
    }

    void Focus(const glm::vec3& center, float radius) {
        Target = center;
        float distance = glm::max(radius * 3.0f, 1.0f);
        Position = Target - Front * distance;
    }

    void ProcessMouseMovement(float xoffset, float yoffset, GLboolean constrainPitch = true) {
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

    void ProcessMouseScroll(float yoffset)
    {
        Zoom -= (float)yoffset;
        if (Zoom < 1.0f)
            Zoom = 1.0f;
        if (Zoom > 45.0f)
            Zoom = 45.0f;
    }

private:
    void updateCameraVectors() {
        glm::vec3 front;
        front.x = cos(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        front.y = sin(glm::radians(Pitch));
        front.z = sin(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        Front = glm::normalize(front);
        Right = glm::normalize(glm::cross(Front, WorldUp));
        Up    = glm::normalize(glm::cross(Right, Front));
    }
};
#endif