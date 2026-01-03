#ifndef SCENEMANAGER_H
#define SCENEMANAGER_H

#include <string>
#include <glad/glad.h>
#include <GLFW/glfw3.h>

void NewScene();
void SaveScene(const std::string& path);
void LoadScene(const std::string& path);
void InitDefaultScene();

// Renders the entire Scene UI (Hierarchy, Inspector, Assets, Menu)
void RenderSceneUI(GLFWwindow* window);

#endif
