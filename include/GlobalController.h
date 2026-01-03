#pragma once

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "GlobalState.h"
#include "imgui.h"

// Callbacks
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
