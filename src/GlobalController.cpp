#include "include/GlobalController.h"
#include "include/GlobalState.h" // For mainRenderer
#include "include/MainRenderer.h" // For MainRenderer class definition
#include <glad/glad.h> // Ensure GL types are available
#include <GLFW/glfw3.h> // Ensure GLFW types are available
#include <iostream>

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    glViewport(0, 0, width, height);
    if (width > 0 && height > 0) {
        // Use MainRenderer to handle resize
        mainRenderer.Resize(width, height);
        
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glfwSwapBuffers(window);
    }
}

void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    // Only process camera mouse movement if cursor is disabled (Camera Mode)
    if (glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_DISABLED) {
        camera.HandleMouseInput(xpos, ypos);
    }
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantCaptureMouse) return;

    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}
