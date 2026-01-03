#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "include/Shader.h"
#include "include/Camera.h"
// #include "include/MeshData.h"
#include "include/Model.h"
#include "include/SceneManager.h"
#include "include/TextureUtils.h"
#include "include/GlobalState.h"
#include "include/Utils.h"
#include "include/PostProcessor.h"
#include "include/Light.h"
#include "include/GlobalController.h"
#include "include/ResourceManager.h"
#include "include/Gizmo.h"
#include "include/MainRenderer.h"

#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <map>
#include <memory>
#include <cmath>

#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

int main()
{
#pragma region 环境,上下文准备
    // glfw: initialize and configure
    // ------------------------------
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // glfw window creation
    // --------------------
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "MyEngine", NULL, NULL);
    if (window == NULL)
    {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);

    // tell GLFW to capture our mouse (initially normal for UI)
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

    // Setup Dear ImGui context
    // ------------------------
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    
    // Unity-like Dark Theme
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    
    // Fine-tuning for a softer, modern look
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;
    style.PopupRounding = 4.0f;
    style.ScrollbarRounding = 9.0f;
    
    // Colors - "Unity Dark" Palette
    ImVec4 color_text = ImVec4(0.90f, 0.90f, 0.90f, 1.00f);
    ImVec4 color_window_bg = ImVec4(0.22f, 0.22f, 0.22f, 1.00f); // #383838
    ImVec4 color_child_bg = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    ImVec4 color_popup_bg = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    ImVec4 color_border = ImVec4(0.12f, 0.12f, 0.12f, 1.00f); // #1F1F1F
    
    style.Colors[ImGuiCol_Text]                   = color_text;
    style.Colors[ImGuiCol_WindowBg]               = color_window_bg;
    style.Colors[ImGuiCol_ChildBg]                = color_child_bg;
    style.Colors[ImGuiCol_PopupBg]                = color_popup_bg;
    style.Colors[ImGuiCol_Border]                 = color_border;
    style.Colors[ImGuiCol_BorderShadow]           = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    
    style.Colors[ImGuiCol_FrameBg]                = ImVec4(0.16f, 0.16f, 0.16f, 1.00f); // #292929
    style.Colors[ImGuiCol_FrameBgHovered]         = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    style.Colors[ImGuiCol_FrameBgActive]          = ImVec4(0.24f, 0.24f, 0.24f, 1.00f);
    
    style.Colors[ImGuiCol_TitleBg]                = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    style.Colors[ImGuiCol_TitleBgActive]          = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    style.Colors[ImGuiCol_TitleBgCollapsed]       = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    
    style.Colors[ImGuiCol_MenuBarBg]              = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    
    style.Colors[ImGuiCol_ScrollbarBg]            = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    style.Colors[ImGuiCol_ScrollbarGrab]          = ImVec4(0.35f, 0.35f, 0.35f, 1.00f); // #595959
    style.Colors[ImGuiCol_ScrollbarGrabHovered]   = ImVec4(0.40f, 0.40f, 0.40f, 1.00f);
    style.Colors[ImGuiCol_ScrollbarGrabActive]    = ImVec4(0.45f, 0.45f, 0.45f, 1.00f);
    
    style.Colors[ImGuiCol_CheckMark]              = ImVec4(0.90f, 0.90f, 0.90f, 1.00f);
    style.Colors[ImGuiCol_SliderGrab]             = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
    style.Colors[ImGuiCol_SliderGrabActive]       = ImVec4(0.45f, 0.45f, 0.45f, 1.00f);
    
    style.Colors[ImGuiCol_Button]                 = ImVec4(0.35f, 0.35f, 0.35f, 1.00f); // #595959
    style.Colors[ImGuiCol_ButtonHovered]          = ImVec4(0.40f, 0.40f, 0.40f, 1.00f);
    style.Colors[ImGuiCol_ButtonActive]           = ImVec4(0.45f, 0.45f, 0.45f, 1.00f);
    
    style.Colors[ImGuiCol_Header]                 = ImVec4(0.28f, 0.28f, 0.28f, 1.00f); // #474747
    style.Colors[ImGuiCol_HeaderHovered]          = ImVec4(0.32f, 0.32f, 0.32f, 1.00f);
    style.Colors[ImGuiCol_HeaderActive]           = ImVec4(0.36f, 0.36f, 0.36f, 1.00f);
    
    style.Colors[ImGuiCol_Separator]              = ImVec4(0.12f, 0.12f, 0.12f, 1.00f);
    style.Colors[ImGuiCol_SeparatorHovered]       = ImVec4(0.20f, 0.20f, 0.20f, 1.00f);
    style.Colors[ImGuiCol_SeparatorActive]        = ImVec4(0.30f, 0.30f, 0.30f, 1.00f);
    
    style.Colors[ImGuiCol_ResizeGrip]             = ImVec4(0.26f, 0.59f, 0.98f, 0.25f);
    style.Colors[ImGuiCol_ResizeGripHovered]      = ImVec4(0.26f, 0.59f, 0.98f, 0.67f);
    style.Colors[ImGuiCol_ResizeGripActive]       = ImVec4(0.26f, 0.59f, 0.98f, 0.95f);
    
    style.Colors[ImGuiCol_Tab]                    = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    style.Colors[ImGuiCol_TabHovered]             = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
    style.Colors[ImGuiCol_TabActive]              = ImVec4(0.35f, 0.35f, 0.35f, 1.00f);
    style.Colors[ImGuiCol_TabUnfocused]           = ImVec4(0.16f, 0.16f, 0.16f, 1.00f);
    style.Colors[ImGuiCol_TabUnfocusedActive]     = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
    
    style.Colors[ImGuiCol_PlotLines]              = ImVec4(0.61f, 0.61f, 0.61f, 1.00f);
    style.Colors[ImGuiCol_PlotLinesHovered]       = ImVec4(1.00f, 0.43f, 0.35f, 1.00f);
    style.Colors[ImGuiCol_PlotHistogram]          = ImVec4(0.90f, 0.70f, 0.00f, 1.00f);
    style.Colors[ImGuiCol_PlotHistogramHovered]   = ImVec4(1.00f, 0.60f, 0.00f, 1.00f);
    style.Colors[ImGuiCol_TextSelectedBg]         = ImVec4(0.26f, 0.59f, 0.98f, 0.35f);
    style.Colors[ImGuiCol_DragDropTarget]         = ImVec4(1.00f, 1.00f, 0.00f, 0.90f);
    style.Colors[ImGuiCol_NavHighlight]           = ImVec4(0.26f, 0.59f, 0.98f, 1.00f);
    style.Colors[ImGuiCol_NavWindowingHighlight]  = ImVec4(1.00f, 1.00f, 1.00f, 0.70f);
    style.Colors[ImGuiCol_NavWindowingDimBg]      = ImVec4(0.80f, 0.80f, 0.80f, 0.20f);
    style.Colors[ImGuiCol_ModalWindowDimBg]       = ImVec4(0.80f, 0.80f, 0.80f, 0.35f);

    // Font Loading
    io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\segoeui.ttf", 18.0f);

    // Setup Platform/Renderer backends
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // glad: load all OpenGL function pointers
    // ---------------------------------------
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cout << "Failed to initialize GLAD" << std::endl;
        return -1;
    }

    #pragma endregion

    // Initialize MainRenderer
    // Moved to after resource loading

 #pragma region Shader加载链接
    // configure global opengl state
    // -----------------------------
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE); // Enable MSAA
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS); // Prevent cubemap seams

    // build and compile our shader programs
    ResourceManager& rm = ResourceManager::GetInstance();
    // Pre-load shaders used by MainRenderer (MainRenderer accesses them via ResourceManager)
    rm.LoadShader("blinn_phong", "shaders/blinn_phong_vs.glsl", "shaders/blinn_phong_fs.glsl");
    rm.LoadShader("pbr", "shaders/pbr_vs.glsl", "shaders/pbr_fs.glsl");
    rm.LoadShader("skybox", "shaders/skybox_vs.glsl", "shaders/skybox_fs.glsl");
    rm.LoadShader("shadow_depth", "shaders/shadow_depth_vs.glsl", "shaders/shadow_depth_fs.glsl");
    rm.LoadShader("toon", "shaders/toon_vs.glsl", "shaders/toon_fs.glsl");
    rm.LoadShader("picking", "shaders/picking_vs.glsl", "shaders/picking_fs.glsl");
    rm.LoadShader("gizmo", "shaders/gizmo_vs.glsl", "shaders/gizmo_fs.glsl");
    rm.LoadShader("light_source", "shaders/pbr_vs.glsl", "shaders/pbr_fs.glsl"); // Fallback/Placeholder

    // IBL Shaders
    rm.LoadShader("irradiance", "shaders/cubemap_vs.glsl", "shaders/irradiance_convolution_fs.glsl");
    rm.LoadShader("prefilter", "shaders/cubemap_vs.glsl", "shaders/prefilter_fs.glsl");
    rm.LoadShader("brdf", "shaders/brdf_vs.glsl", "shaders/brdf_fs.glsl");

    // SSAO Shaders
    rm.LoadShader("ssao_geometry", "shaders/ssao_geometry_vs.glsl", "shaders/ssao_geometry_fs.glsl");
    rm.LoadShader("ssao", "shaders/ssao_vs.glsl", "shaders/ssao_fs.glsl");
    rm.LoadShader("ssao_blur", "shaders/ssao_vs.glsl", "shaders/ssao_blur_fs.glsl");

    // Load Textures
    std::vector<std::string> faces
    {
        "Resource/Texture/Cubemap/px.png",
        "Resource/Texture/Cubemap/nx.png",
        "Resource/Texture/Cubemap/py.png",
        "Resource/Texture/Cubemap/ny.png",
        "Resource/Texture/Cubemap/pz.png",
        "Resource/Texture/Cubemap/nz.png"
    };
    rm.LoadCubemap("skybox_texture", faces);

    // Initialize MainRenderer after resources are loaded
    mainRenderer.Initialize(SCR_WIDTH, SCR_HEIGHT);

    #pragma endregion

#pragma region 场景初始化
    // Initialize Default Scene
    InitDefaultScene();
    #pragma endregion


 #pragma region 帧缓冲

    // Selected Object Index (-1 means none)
    selectedObjectIdx = 0;

    // Framebuffer configuration is now handled by MainRenderer

    #pragma endregion 

    // Initialize Gizmo System
    Gizmo gizmo;

#pragma region 渲染循环开始
    while (!glfwWindowShouldClose(window))//关闭和esc摁下触发
    {
        #pragma region 键盘输入 imgui 新帧 计算两帧间隔
        float currentFrame = static_cast<float>(glfwGetTime());//帧数和移动速度成正比
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;
        
        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Camera Control Logic: Toggle Cursor Mode
        static bool isCameraActive = false;
        bool rightMousePressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
        
        if (rightMousePressed) {
            // Only enter camera mode if not already active and mouse is not interacting with UI
            if (!isCameraActive && !ImGui::GetIO().WantCaptureMouse) {
                isCameraActive = true;
                glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
                camera.ResetMouse();
            }
        } else {
            if (isCameraActive) {
                isCameraActive = false;
                glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            }
        }

        if (isCameraActive) {
            camera.ProcessInput(window, deltaTime);
        }

        glfwSwapInterval(1);//开启垂直同步会锁帧数（GPU等待） 也可以根据时间让CPU等待
        

        // 渲染UI
        RenderSceneUI(window);

        ImGuiIO& io = ImGui::GetIO();
        SceneRenderRect sceneRect = camera.ComputeSceneRenderRect(window);

        gizmo.ProcessInput(window);

        // Picking Logic
        bool pendingPick = false;
        int pendingPickX = 0;
        int pendingPickY = 0;

        if (!io.WantCaptureMouse && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !gizmo.IsDragging()) {
            int winW, winH;
            glfwGetFramebufferSize(window, &winW, &winH);
            ImVec2 mp = ImGui::GetMousePos();
            
            // Use Screen/ImGui coordinates for input check
            if (mp.x >= sceneRect.screenX && mp.x < sceneRect.screenX + sceneRect.screenW &&
                mp.y >= sceneRect.screenY && mp.y < sceneRect.screenY + sceneRect.screenH) {
                
                // Convert to relative coordinate within the scene viewport (0.0 to 1.0)
                float u = (mp.x - sceneRect.screenX) / sceneRect.screenW;
                float v = (mp.y - sceneRect.screenY) / sceneRect.screenH;
                
                // Map to Framebuffer Pixel Coordinates
                // MainRenderer renders the scene to the full size of the framebuffer (m_ScrWidth x m_ScrHeight)
                // So we map the relative (u,v) to the actual framebuffer size.
                pendingPickX = (int)(u * (float)winW);
                pendingPickY = (int)(v * (float)winH);
                
                pendingPick = true;
            }
        }

        // Render Picking Pass
        // Only render picking if we actually clicked? Or every frame?
        // To be safe and support "hover" effects later, we might want every frame.
        // But for now, let's do it every frame as before.
        mainRenderer.RenderPicking(camera, sceneObjects);

        if (pendingPick) {
            int pickedId = mainRenderer.GetEntityIDAt(pendingPickX, pendingPickY);
            if (pickedId == -1) {
                selectedObjectIdx = -1;
            } else {
                if (pickedId >= 0 && pickedId < (int)sceneObjects.size()) {
                    selectedObjectIdx = pickedId;
                }
            }
        }

        if (selectedObjectIdx >= 0 && selectedObjectIdx < (int)sceneObjects.size()) {
            SceneObject& sel = sceneObjects[(size_t)selectedObjectIdx];
            gizmo.Update(window, camera, sceneRect, sel, pendingPick);
            
            // Render gizmo lines
            gizmo.Render(camera, sceneRect, sel);
        }

        #pragma endregion


        #pragma region  Main Render
        
        // Use MainRenderer for the heavy lifting
        mainRenderer.Render(camera, sceneObjects, sceneRect, deltaTime, currentFrame);

        // Point Light Overlay (UI)
        // Kept in main.cpp for now as it relies on ImGui DrawList and SceneRect logic tightly coupled here
        {
            const float sceneAspect = 1920.0f / 1080.0f;
            float renderW = sceneRect.renderWGL;
            float renderH = sceneRect.renderHGL;
            float renderX = sceneRect.renderXGL;
            float renderY = sceneRect.renderYGL;

            glViewport((GLint)renderX, (GLint)renderY, (GLint)renderW, (GLint)renderH);
            glm::mat4 overlayProjection = glm::perspective(glm::radians(camera.Zoom), sceneAspect, 0.1f, 100.0f);
            glm::mat4 overlayView = camera.GetViewMatrix();
            ImDrawList* drawList = ImGui::GetForegroundDrawList();
            
            for (const auto& obj : sceneObjects) {
                if (obj.type == POINT_LIGHT) {
                    glm::vec4 clipSpace = overlayProjection * overlayView * glm::vec4(obj.position, 1.0f);
                    if (clipSpace.w > 0.0f) { 
                        glm::vec3 ndc = glm::vec3(clipSpace) / clipSpace.w;
                        float screenX_norm = (ndc.x + 1.0f) * 0.5f;
                        float screenY_norm = (1.0f - ndc.y) * 0.5f; 
                        float finalX = sceneRect.screenX + screenX_norm * sceneRect.screenW;
                        float finalY = sceneRect.screenY + screenY_norm * sceneRect.screenH;
                        
                        drawList->AddCircleFilled(ImVec2(finalX, finalY), 10.0f, IM_COL32(255, 255, 0, 200));
                        drawList->AddCircle(ImVec2(finalX, finalY), 10.0f, IM_COL32(255, 255, 255, 255));
                        
                        ImVec2 mousePos = ImGui::GetMousePos();
                        float dist = sqrt(pow(mousePos.x - finalX, 2) + pow(mousePos.y - finalY, 2));
                        if (dist < 15.0f && ImGui::IsMouseClicked(0)) {
                            for(size_t i=0; i<sceneObjects.size(); ++i) {
                                if(&sceneObjects[i] == &obj) {
                                    selectedObjectIdx = (int)i;
                                    break;
                                }
                            }
                        }
                    }
                }
            }
        }
        
        #pragma endregion
        
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwTerminate();
    return 0;
}
#pragma endregion
