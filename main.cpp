#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include "BoundsUtil.h"
#include "Camera.h"
#include "Log.h"
#include "Scene.h"
#include "Renderer.h"
#include "EditorUI.h"
#include "PathUtil.h"

#include "imgui.h"

#include <algorithm>
#include <cstdio>
#include <iostream>
#include <thread>
#include <chrono>
#include <filesystem>

namespace {
unsigned int SCR_WIDTH = 1600;
unsigned int SCR_HEIGHT = 900;

Camera camera(glm::vec3(0.0f, 1.0f, 5.0f));
bool g_OrbitActive = false; // RMB drag
bool g_PanActive = false;   // MMB drag
bool g_HasLastMouse = false;
double g_LastX = 0.0;
double g_LastY = 0.0;
bool g_FPrev = false;
float deltaTime = 0.0f;
float lastFrame = 0.0f;

EditorLayout* g_Layout = nullptr;

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow* window, Scene& scene);
}

int main() {
    namespace fs = std::filesystem;
    fs::path cwd = fs::current_path();
    if (fs::exists(cwd / "Resource") && fs::exists(cwd / "shaders")) {
        PathUtil::SetProjectRoot(cwd);
    } else if (fs::exists(cwd / ".." / "Resource")) {
        PathUtil::SetProjectRoot((cwd / "..").lexically_normal());
    }

    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Keep the default window inside the usable desktop area. Work area is in
    // the same screen-coordinate space as window sizes (handles DPI scaling).
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "OpenGL Renderer", NULL, NULL);
    if (!window) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    if (monitor) {
        int waX = 0, waY = 0, waW = 0, waH = 0;
        glfwGetMonitorWorkarea(monitor, &waX, &waY, &waW, &waH);
        if (waW > 0 && waH > 0) {
            SCR_WIDTH = std::min<unsigned>(SCR_WIDTH, static_cast<unsigned>(waW));
            SCR_HEIGHT = std::min<unsigned>(SCR_HEIGHT, static_cast<unsigned>(waH));
            glfwSetWindowSize(window, static_cast<int>(SCR_WIDTH), static_cast<int>(SCR_HEIGHT));
            glfwSetWindowPos(window, waX + (waW - static_cast<int>(SCR_WIDTH)) / 2,
                                     waY + (waH - static_cast<int>(SCR_HEIGHT)) / 2);
        }
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // vsync paces the frame; manual sleep_for is too coarse on Windows
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }
    glEnable(GL_DEPTH_TEST);
    Log::Info("OpenGL " + std::string(reinterpret_cast<const char*>(glGetString(GL_VERSION))) + " initialized");

    EditorUI editor;
    editor.Init(window);

    Renderer renderer;
    // Initial size; Viewport will resize to panel content each frame
    renderer.Init(1280, 720);
    Log::Info("Renderer initialized");

    Scene scene;
    scene.CreateDefaultDemo();

    EditorLayout layout;
    g_Layout = &layout;

    double accumDraw = 0.0;
    double accumSwap = 0.0;
    double accumPanels = 0.0;
    double accumViewport = 0.0;
    double accumEnd = 0.0;
    double accumPoll = 0.0;
    double accumHot = 0.0;
    double accumBegin = 0.0;
    double accumInput = 0.0;
    int statFrames = 0;
    int statWindows = 0;

    while (!glfwWindowShouldClose(window)) {
        const double frameStart = glfwGetTime();
        glfwPollEvents();
        const double pollEnd = glfwGetTime();

        float currentFrame = static_cast<float>(frameStart);
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        renderer.UpdateHotReload(deltaTime);
        const double hotEnd = glfwGetTime();

        editor.BeginFrame();
        const double beginEnd = glfwGetTime();
        processInput(window, scene);
        const double inputEnd = glfwGetTime();
        const double panelsStart = inputEnd;
        editor.DrawPanels(scene, window, layout);
        const double viewportStart = glfwGetTime();
        editor.DrawViewport(scene, renderer, camera, layout);
        const double endStart = glfwGetTime();
        editor.EndFrame(window);

        const double drawEnd = glfwGetTime();
        glfwSwapBuffers(window);
        const double swapEnd = glfwGetTime();

        accumDraw += drawEnd - frameStart;
        accumSwap += swapEnd - drawEnd;
        accumPanels += viewportStart - panelsStart;
        accumViewport += endStart - viewportStart;
        accumEnd += drawEnd - endStart;
        accumPoll += pollEnd - frameStart;
        accumHot += hotEnd - pollEnd;
        accumBegin += beginEnd - hotEnd;
        accumInput += inputEnd - beginEnd;
        if (++statFrames == 240) {
            if (statWindows < 3) {
                char buf[400];
                std::snprintf(buf, sizeof(buf),
                              "CPU frame avg: submit=%.2f swap=%.2f | poll=%.2f hot=%.2f begin=%.2f input=%.2f panels=%.2f viewport=%.2f end=%.2f",
                              accumDraw / statFrames * 1000.0,
                              accumSwap / statFrames * 1000.0,
                              accumPoll / statFrames * 1000.0,
                              accumHot / statFrames * 1000.0,
                              accumBegin / statFrames * 1000.0,
                              accumInput / statFrames * 1000.0,
                              accumPanels / statFrames * 1000.0,
                              accumViewport / statFrames * 1000.0,
                              accumEnd / statFrames * 1000.0);
                Log::Info(buf);
            }
            ++statWindows;
            accumDraw = accumSwap = accumPanels = accumViewport = accumEnd = 0.0;
            accumPoll = accumHot = accumBegin = accumInput = 0.0;
            statFrames = 0;
        }

        const double frameElapsed = glfwGetTime() - frameStart;
        (void)frameElapsed;
    }

    editor.Shutdown();
    g_Layout = nullptr;
    glfwTerminate();
    return 0;
}

namespace {

void processInput(GLFWwindow* window, Scene& scene) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    const bool viewportOk = g_Layout && g_Layout->viewportHovered && !g_Layout->gizmoBusy;

    if (g_OrbitActive || g_PanActive) {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camera.ProcessKeyboard(FORWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camera.ProcessKeyboard(BACKWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camera.ProcessKeyboard(LEFT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camera.ProcessKeyboard(RIGHT, deltaTime);
    } else if (viewportOk) {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camera.ProcessKeyboard(FORWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camera.ProcessKeyboard(BACKWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camera.ProcessKeyboard(LEFT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camera.ProcessKeyboard(RIGHT, deltaTime);
    }

    // F = frame the selected entity
    const bool fNow = glfwGetKey(window, GLFW_KEY_F) == GLFW_PRESS;
    if (fNow && !g_FPrev && scene.Valid(scene.selected)) {
        glm::vec3 center = scene.WorldPosition(scene.selected);
        float radius = 2.0f;
        if (scene.HasMesh(scene.selected)) {
            AABB box = WorldMeshBounds(scene.meshes.at(scene.selected),
                                       scene.WorldMatrix(scene.selected));
            center = (box.min + box.max) * 0.5f;
            radius = glm::length(box.max - box.min) * 0.5f;
        }
        camera.Focus(center, radius);
    }
    g_FPrev = fNow;
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    (void)window;
    if (width > 0 && height > 0) {
        SCR_WIDTH = width;
        SCR_HEIGHT = height;
        // FBO size follows the viewport panel, not the OS window
    }
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    (void)mods;
    (void)window;
    const bool hovered = g_Layout && g_Layout->viewportHovered && !g_Layout->gizmoBusy;

    if (button == GLFW_MOUSE_BUTTON_RIGHT) {
        if (action == GLFW_PRESS && hovered) {
            g_OrbitActive = true;
            g_HasLastMouse = false; // drop the first jump
        } else if (action == GLFW_RELEASE) {
            g_OrbitActive = false;
        }
    } else if (button == GLFW_MOUSE_BUTTON_MIDDLE) {
        if (action == GLFW_PRESS && hovered) {
            g_PanActive = true;
            g_HasLastMouse = false;
        } else if (action == GLFW_RELEASE) {
            g_PanActive = false;
        }
    }
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    (void)window;
    if (!g_OrbitActive && !g_PanActive) {
        g_HasLastMouse = false;
        return;
    }

    if (!g_HasLastMouse) {
        g_LastX = xpos;
        g_LastY = ypos;
        g_HasLastMouse = true;
        return;
    }

    const double dx = xpos - g_LastX;
    const double dy = g_LastY - ypos; // screen y grows downward
    g_LastX = xpos;
    g_LastY = ypos;

    if (g_OrbitActive)
        camera.Orbit(static_cast<float>(dx), static_cast<float>(dy));
    else
        camera.Pan(static_cast<float>(dx), static_cast<float>(dy));
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    (void)window;
    (void)xoffset;
    if (!g_Layout || !g_Layout->viewportHovered) return;
    camera.Dolly(static_cast<float>(yoffset));
}

} // namespace
