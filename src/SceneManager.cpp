#include "../include/SceneManager.h"
#include "../include/GlobalState.h"
#include "../include/MainRenderer.h"
#include "../include/TextureUtils.h"
#include "../include/Utils.h"
#include "../include/stb_image.h"
#include "../include/ResourceManager.h"
#include "imgui.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <filesystem>
#include <algorithm>
#include <cstring>

namespace fs = std::filesystem;

void InitDefaultScene() {
    // Load PBR Textures
    stbi_set_flip_vertically_on_load(true);
    ResourceManager& rm = ResourceManager::GetInstance();
    unsigned int commonAlbedo = rm.LoadTexture2D("Resource/Texture/PBR/albedo.png", true); // sRGB = true
    unsigned int commonNormal = rm.LoadTexture2D("Resource/Texture/PBR/normal.png", false);
    unsigned int commonMetallic = rm.LoadTexture2D("Resource/Texture/PBR/metallic.png", false);
    // unsigned int commonRoughness = loadTexture("Resource/Texture/PBR/roughness.png");
    unsigned int commonRoughness = 0; // File missing, set to 0
    unsigned int commonAO = rm.LoadTexture2D("Resource/Texture/PBR/ao.png", false);
    stbi_set_flip_vertically_on_load(false); // Reset for other textures if needed

    // Initialize Scene Objects
    // sceneObjects vector is global
    
    // Add multiple spheres with different parameters
    SceneObject sphere1("Sphere 1 (Textured)", SPHERE, glm::vec3(-2.0f, 1.0f, 0.0f));
    sphere1.material->albedo = glm::vec3(1.0f, 1.0f, 1.0f); // White base for texture
    sphere1.material->metallic = 0.9f;
    sphere1.material->roughness = 0.1f;
    // Assign textures to sphere 1
    sphere1.material->albedoMap = commonAlbedo;
    sphere1.material->normalMap = commonNormal;
    sphere1.material->metallicMap = commonMetallic;
    sphere1.material->roughnessMap = commonRoughness;
    sphere1.material->aoMap = commonAO;
    sceneObjects.push_back(sphere1);
    
    SceneObject sphere2("Sphere 2 (Plastic Red)", SPHERE, glm::vec3(0.0f, 1.0f, 0.0f));
    sphere2.material->albedo = glm::vec3(1.0f, 0.0f, 0.0f);
    sphere2.material->metallic = 0.0f;
    sphere2.material->roughness = 0.5f;
    sceneObjects.push_back(sphere2);
    
    SceneObject sphere3("Sphere 3 (Rough Gold)", SPHERE, glm::vec3(2.0f, 1.0f, 0.0f));
    sphere3.material->albedo = glm::vec3(1.0f, 0.8f, 0.1f);
    sphere3.material->metallic = 1.0f;
    sphere3.material->roughness = 0.8f;
    sceneObjects.push_back(sphere3);

    // Add Floor
    SceneObject floor("Floor", CUBE, glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(10.0f, 0.1f, 10.0f));
    floor.material->albedo = glm::vec3(0.2f, 0.2f, 0.2f); // Grey floor
    floor.material->diffuseColor = glm::vec3(0.2f, 0.2f, 0.2f);
    floor.material->type = PBR; 
    floor.material->metallic = 0.0f;
    floor.material->roughness = 0.8f;
    sceneObjects.push_back(floor);

    // Add Lights
    SceneObject sun("Sun (Directional)", DIRECTIONAL_LIGHT, glm::vec3(0.0f));
    sun.direction = glm::vec3(-0.2f, -1.0f, -0.3f);
    sun.lightColor = glm::vec3(2.0f, 2.0f, 2.0f); // Reduced intensity from 5.0 to 2.0
    sceneObjects.push_back(sun);
}

void NewScene() {
    sceneObjects.clear();
    selectedObjectIdx = -1;
    g_CurrentScenePath = "";

    // Reset Globals
    g_AmbientIntensity = 0.082f;
    g_Exposure = 1.0f;
    g_Gamma = 2.2f;
    g_Bloom = true;
    g_AAMode = AA_FXAA;
    g_BloomThresholdParam = 0.1f;
    g_BloomIntensityParam = 0.05f;
    g_BloomBlurIterations = 3;
    g_UseVolumetricFog = false;
    g_UseSSR = true;

    mainRenderer.Resize(SCR_WIDTH, SCR_HEIGHT);

    // Add Sun
    SceneObject sun("Sun (Directional)", DIRECTIONAL_LIGHT, glm::vec3(0.0f));
    sun.direction = glm::vec3(-0.2f, -1.0f, -0.3f);
    sun.lightColor = glm::vec3(2.0f);
    sceneObjects.push_back(sun);
}

void SaveScene(const std::string& path) {
    std::ofstream out(path);
    if (!out.is_open()) return;

    g_CurrentScenePath = path;

    out << "Global\n";
    out << "Ambient " << g_AmbientIntensity << "\n";
    out << "Exposure " << g_Exposure << "\n";
    out << "Gamma " << g_Gamma << "\n";
    out << "Bloom " << g_Bloom << "\n";
    out << "BloomThreshold " << g_BloomThresholdParam << "\n";
    out << "BloomIntensity " << g_BloomIntensityParam << "\n";
    out << "BloomBlur " << g_BloomBlurIterations << "\n";
    out << "AAMode " << (int)g_AAMode << "\n";
    out << "MSAASamples " << g_MSAASamples << "\n";
    
    // Volumetric Fog
    out << "VolFogEnabled " << g_UseVolumetricFog << "\n";
    out << "VolFogColor " << g_VolFogColor.x << " " << g_VolFogColor.y << " " << g_VolFogColor.z << "\n";
    out << "VolFogDensity " << g_VolFogDensity << "\n";
    out << "VolFogIntensity " << g_VolFogIntensity << "\n";
    out << "VolFogStartDist " << g_VolFogStartDistance << "\n";
    out << "VolFogMaxDist " << g_VolFogMaxDistance << "\n";
    out << "VolFogHeight " << g_VolFogHeight << "\n";
    out << "VolFogHeightFalloff " << g_VolFogHeightFalloff << "\n";
    out << "VolFogSteps " << g_VolFogSteps << "\n";
    out << "VolFogNoiseScale " << g_VolFogNoiseScale << "\n";
    out << "VolFogNoiseStrength " << g_VolFogNoiseStrength << "\n";
    out << "VolFogNoiseSpeed " << g_VolFogNoiseSpeed << "\n";
    out << "VolFogWindDir " << g_VolFogWindDir.x << " " << g_VolFogWindDir.y << " " << g_VolFogWindDir.z << "\n";

    // SSR
    out << "SSREnabled " << g_UseSSR << "\n";
    out << "SSRIntensity " << g_SSRIntensity << "\n";
    out << "SSRMaxSteps " << g_SSRMaxSteps << "\n";
    out << "SSRStepSize " << g_SSRStepSize << "\n";
    out << "SSRMaxDist " << g_SSRMaxDistance << "\n";
    out << "SSRThickness " << g_SSRThickness << "\n";
    out << "SSRRayBias " << g_SSRRayBias << "\n";
    out << "SSRFresnelPower " << g_SSRFresnelPower << "\n";
    out << "SSREdgeFade " << g_SSREdgeFade << "\n";

    // SSAO
    out << "SSAOEnabled " << g_UseSSAO << "\n";
    out << "SSAOKernel " << g_SSAOKernelSize << "\n";
    out << "SSAORadius " << g_SSAORadius << "\n";
    out << "SSAOBias " << g_SSAOBias << "\n";
    out << "SSAOPower " << g_SSAOPower << "\n";



    // Shadow
    out << "ShadowMode " << (int)g_ShadowMode << "\n";
    out << "PCSSSamples " << g_PCSSSampleCount << "\n";
    out << "PCSSSearchRadius " << g_PCSSSearchRadius << "\n";
    out << "PCSSLightSize " << g_PCSSLightSize << "\n";

    for (const auto& obj : sceneObjects) {
        out << "Object\n";
        out << "Name " << obj.name << "\n";
        out << "Type " << obj.type << "\n";
        out << "Pos " << obj.position.x << " " << obj.position.y << " " << obj.position.z << "\n";
        out << "Rot " << obj.rotation.x << " " << obj.rotation.y << " " << obj.rotation.z << "\n";
        out << "Scale " << obj.scale.x << " " << obj.scale.y << " " << obj.scale.z << "\n";
        
        out << "MatType " << obj.material->type << "\n";
        
        if (obj.type == DIRECTIONAL_LIGHT || obj.type == POINT_LIGHT) {
             out << "LightColor " << obj.lightColor.x << " " << obj.lightColor.y << " " << obj.lightColor.z << "\n";
             out << "Intensity " << obj.intensity << "\n";
             if (obj.type == DIRECTIONAL_LIGHT) {
                 out << "Direction " << obj.direction.x << " " << obj.direction.y << " " << obj.direction.z << "\n";
             }
        }

        if (obj.material->type == PBR || obj.material->type == TRANSPARENT_MATERIAL) {
            out << "Albedo " << obj.material->albedo.x << " " << obj.material->albedo.y << " " << obj.material->albedo.z << "\n";
            out << "Metallic " << obj.material->metallic << "\n";
            out << "Roughness " << obj.material->roughness << "\n";
            out << "AO " << obj.material->ao << "\n";
            // Texture Paths
            if (!obj.material->albedoPath.empty()) out << "AlbedoPath " << obj.material->albedoPath << "\n";
            if (!obj.material->normalPath.empty()) out << "NormalPath " << obj.material->normalPath << "\n";
            if (!obj.material->metallicPath.empty()) out << "MetallicPath " << obj.material->metallicPath << "\n";
            if (!obj.material->roughnessPath.empty()) out << "RoughnessPath " << obj.material->roughnessPath << "\n";
            if (!obj.material->aoPath.empty()) out << "AOPath " << obj.material->aoPath << "\n";
        } else {
            out << "Diffuse " << obj.material->diffuseColor.x << " " << obj.material->diffuseColor.y << " " << obj.material->diffuseColor.z << "\n";
            out << "Shininess " << obj.material->shininess << "\n";
            if (!obj.material->diffusePath.empty()) out << "DiffusePath " << obj.material->diffusePath << "\n";
            if (!obj.material->normalPath.empty()) out << "NormalPath " << obj.material->normalPath << "\n"; 
        }

        if (obj.type == MODEL) {
            if (!obj.modelPath.empty()) out << "ModelPath " << obj.modelPath << "\n";
        }

        out << "EndObject\n";
    }
}

void LoadScene(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return;

    g_CurrentScenePath = path;

    sceneObjects.clear(); 
    selectedObjectIdx = -1;
    
    std::string line;
    SceneObject* currentObj = nullptr;

    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string key;
        ss >> key;

        if (key == "Global") continue;
        if (key == "Ambient") ss >> g_AmbientIntensity;
        else if (key == "Exposure") ss >> g_Exposure;
        else if (key == "Gamma") ss >> g_Gamma;
        else if (key == "Bloom") ss >> g_Bloom;
        else if (key == "BloomThreshold") ss >> g_BloomThresholdParam;
        else if (key == "BloomIntensity") ss >> g_BloomIntensityParam;
        else if (key == "BloomBlur") ss >> g_BloomBlurIterations;
        else if (key == "AAMode") { int m; ss >> m; g_AAMode = (AntiAliasingMode)m; }
        else if (key == "MSAASamples") ss >> g_MSAASamples;
        else if (key == "FXAA") { 
            bool f; ss >> f; 
            g_AAMode = f ? AA_FXAA : AA_NONE; 
        }

        // Volumetric Fog
        else if (key == "VolFogEnabled") ss >> g_UseVolumetricFog;
        else if (key == "VolFogColor") ss >> g_VolFogColor.x >> g_VolFogColor.y >> g_VolFogColor.z;
        else if (key == "VolFogDensity") ss >> g_VolFogDensity;
        else if (key == "VolFogIntensity") ss >> g_VolFogIntensity;
        else if (key == "VolFogStartDist") ss >> g_VolFogStartDistance;
        else if (key == "VolFogMaxDist") ss >> g_VolFogMaxDistance;
        else if (key == "VolFogHeight") ss >> g_VolFogHeight;
        else if (key == "VolFogHeightFalloff") ss >> g_VolFogHeightFalloff;
        else if (key == "VolFogSteps") ss >> g_VolFogSteps;
        else if (key == "VolFogNoiseScale") ss >> g_VolFogNoiseScale;
        else if (key == "VolFogNoiseStrength") ss >> g_VolFogNoiseStrength;
        else if (key == "VolFogNoiseSpeed") ss >> g_VolFogNoiseSpeed;
        else if (key == "VolFogWindDir") ss >> g_VolFogWindDir.x >> g_VolFogWindDir.y >> g_VolFogWindDir.z;

        // SSR
        else if (key == "SSREnabled") ss >> g_UseSSR;
        else if (key == "SSRIntensity") ss >> g_SSRIntensity;
        else if (key == "SSRMaxSteps") ss >> g_SSRMaxSteps;
        else if (key == "SSRStepSize") ss >> g_SSRStepSize;
        else if (key == "SSRMaxDist") ss >> g_SSRMaxDistance;
        else if (key == "SSRThickness") ss >> g_SSRThickness;
        else if (key == "SSRRayBias") ss >> g_SSRRayBias;
        else if (key == "SSRFresnelPower") ss >> g_SSRFresnelPower;
        else if (key == "SSREdgeFade") ss >> g_SSREdgeFade;

        // SSAO
        else if (key == "SSAOEnabled") ss >> g_UseSSAO;
        else if (key == "SSAOKernel") ss >> g_SSAOKernelSize;
        else if (key == "SSAORadius") ss >> g_SSAORadius;
        else if (key == "SSAOBias") ss >> g_SSAOBias;
        else if (key == "SSAOPower") ss >> g_SSAOPower;

        // Shadow
        else if (key == "ShadowMode") { int m; ss >> m; g_ShadowMode = (ShadowMode)m; }
        else if (key == "PCSSSamples") ss >> g_PCSSSampleCount;
        else if (key == "PCSSSearchRadius") ss >> g_PCSSSearchRadius;
        else if (key == "PCSSLightSize") ss >> g_PCSSLightSize;
        
        else if (key == "Object") {
            sceneObjects.emplace_back("Temp", SPHERE, glm::vec3(0));
            currentObj = &sceneObjects.back();
        }
        else if (key == "EndObject") {
            currentObj = nullptr;
        }
        else if (currentObj) {
            if (key == "Name") { std::string n; std::getline(ss, n); if(!n.empty()) currentObj->name = n.substr(1); } 
            else if (key == "Type") { int t; ss >> t; currentObj->type = (ObjectType)t; }
            else if (key == "Pos") ss >> currentObj->position.x >> currentObj->position.y >> currentObj->position.z;
            else if (key == "Rot") ss >> currentObj->rotation.x >> currentObj->rotation.y >> currentObj->rotation.z;
            else if (key == "Scale") ss >> currentObj->scale.x >> currentObj->scale.y >> currentObj->scale.z;
            else if (key == "MatType") { int t; ss >> t; currentObj->material->type = (MaterialType)t; }
            
            else if (key == "LightColor") ss >> currentObj->lightColor.x >> currentObj->lightColor.y >> currentObj->lightColor.z;
            else if (key == "Intensity") ss >> currentObj->intensity;
            else if (key == "Direction") ss >> currentObj->direction.x >> currentObj->direction.y >> currentObj->direction.z;

            // Material Properties
            else if (key == "Albedo") ss >> currentObj->material->albedo.x >> currentObj->material->albedo.y >> currentObj->material->albedo.z;
            else if (key == "Metallic") ss >> currentObj->material->metallic;
            else if (key == "Roughness") ss >> currentObj->material->roughness;
            else if (key == "AO") ss >> currentObj->material->ao;
            
            else if (key == "Diffuse") ss >> currentObj->material->diffuseColor.x >> currentObj->material->diffuseColor.y >> currentObj->material->diffuseColor.z;
            else if (key == "Shininess") ss >> currentObj->material->shininess;

            // Texture Paths and Loading
            else if (key == "AlbedoPath") { 
                std::string p; std::getline(ss, p); 
                if(!p.empty()) { 
                    currentObj->material->albedoPath = p.substr(1); 
                    currentObj->material->albedoMap = ResourceManager::GetInstance().LoadTexture2D(currentObj->material->albedoPath.c_str());
                } 
            }
            else if (key == "NormalPath") { 
                std::string p; std::getline(ss, p); 
                if(!p.empty()) { 
                    currentObj->material->normalPath = p.substr(1); 
                    currentObj->material->normalMap = ResourceManager::GetInstance().LoadTexture2D(currentObj->material->normalPath.c_str());
                } 
            }
            else if (key == "MetallicPath") { 
                std::string p; std::getline(ss, p); 
                if(!p.empty()) { 
                    currentObj->material->metallicPath = p.substr(1); 
                    currentObj->material->metallicMap = ResourceManager::GetInstance().LoadTexture2D(currentObj->material->metallicPath.c_str());
                } 
            }
            else if (key == "RoughnessPath") { 
                std::string p; std::getline(ss, p); 
                if(!p.empty()) { 
                    currentObj->material->roughnessPath = p.substr(1); 
                    currentObj->material->roughnessMap = ResourceManager::GetInstance().LoadTexture2D(currentObj->material->roughnessPath.c_str());
                } 
            }
            else if (key == "AOPath") { 
                std::string p; std::getline(ss, p); 
                if(!p.empty()) { 
                    currentObj->material->aoPath = p.substr(1); 
                    currentObj->material->aoMap = ResourceManager::GetInstance().LoadTexture2D(currentObj->material->aoPath.c_str());
                } 
            }
            else if (key == "DiffusePath") { 
                std::string p; std::getline(ss, p); 
                if(!p.empty()) { 
                    currentObj->material->diffusePath = p.substr(1); 
                    // Reuse albedoMap for diffuse texture in Blinn-Phong
                    currentObj->material->albedoMap = ResourceManager::GetInstance().LoadTexture2D(currentObj->material->diffusePath.c_str());
                } 
            }

            else if (key == "ModelPath") {
                std::string p; std::getline(ss, p);
                if (!p.empty()) {
                    currentObj->modelPath = p.substr(1);
                    currentObj->modelPtr = std::make_shared<Model>(currentObj->modelPath);
                }
            }
        }
    }

    mainRenderer.Resize(SCR_WIDTH, SCR_HEIGHT);
}

void RenderSceneUI(GLFWwindow* window) {
    // Layout Config
    const float leftPanelWidth = 250.0f; 
    const float rightPanelWidth = 300.0f;
    const float menuBarHeight = 30.0f;
    
    // 1. Calculate Full Window Dimensions (0,0 to Width,Height)
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImVec2 workPos = viewport->WorkPos; 
    ImVec2 workSize = viewport->WorkSize;

    // --- Top Menu Bar (Custom Window) ---
    // Position: Between Sidebars, Top
    ImGui::SetNextWindowPos(ImVec2(workPos.x + leftPanelWidth, workPos.y));
    ImGui::SetNextWindowSize(ImVec2(workSize.x - leftPanelWidth - rightPanelWidth, menuBarHeight));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f); // Seamless
    if (ImGui::Begin("TopMenuBar", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoBackground))
    {
        if (ImGui::BeginMenuBar())
        {
            if (ImGui::BeginMenu("File"))
            {
                if (ImGui::MenuItem("New Scene")) NewScene();
                if (ImGui::MenuItem("Save Scene")) {
                    if (!g_CurrentScenePath.empty()) {
                        SaveScene(g_CurrentScenePath);
                    } else {
                        std::string path = SaveFileDialog();
                        if (!path.empty()) SaveScene(path);
                    }
                }
                if (ImGui::MenuItem("Save Scene As...")) {
                     std::string path = SaveFileDialog();
                     if (!path.empty()) SaveScene(path);
                }
                if (ImGui::MenuItem("Load Scene")) {
                    std::string path = OpenFileDialog("Scene Files\0*.scene\0All Files\0*.*\0");
                    if (!path.empty()) LoadScene(path);
                }
                if (ImGui::MenuItem("Exit")) glfwSetWindowShouldClose(window, true);
                ImGui::EndMenu();
            }
            
            if (ImGui::BeginMenu("View"))
            {
                ImGui::MenuItem("Show Grid", nullptr, true); // Placeholder
                ImGui::EndMenu();
            }

            // FPS Counter (Right Aligned)
            std::string fpsText = "FPS: " + std::to_string((int)ImGui::GetIO().Framerate);
            float textWidth = ImGui::CalcTextSize(fpsText.c_str()).x;
            
            ImGui::SetCursorPosX(ImGui::GetWindowWidth() - textWidth - 20.0f);
            ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);

            ImGui::EndMenuBar();
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();
    
    // 2. Scene Hierarchy (Left Panel) - Full Height
    // Position: Top-Left (workPos.x, workPos.y)
    // Size: (leftPanelWidth, workSize.y)
    ImGui::SetNextWindowPos(ImVec2(workPos.x, workPos.y));
    ImGui::SetNextWindowSize(ImVec2(leftPanelWidth, workSize.y));
    
    if (ImGui::Begin("Scene Hierarchy", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysVerticalScrollbar))
    {
        ImGui::Dummy(ImVec2(0.0f, 10.0f));
        ImGui::Text("Scene Objects");
        ImGui::Separator();
        // ... (Content)
        for (int i = 0; i < sceneObjects.size(); ++i)
        {
            ImGui::PushID(i);
            bool selected = (selectedObjectIdx == i);
            if (ImGui::Selectable(sceneObjects[i].name.c_str(), selected))
            {
                selectedObjectIdx = i;
            }
            
            // Context Menu for each item
            if (ImGui::BeginPopupContextItem())
            {
                selectedObjectIdx = i; 
                
                static char renameBuf[64];
                if (ImGui::IsWindowAppearing())
                    strcpy(renameBuf, sceneObjects[i].name.c_str());
                    
                ImGui::Text("Edit Object");
                ImGui::Separator();
                
                if (ImGui::InputText("Name", renameBuf, IM_ARRAYSIZE(renameBuf), ImGuiInputTextFlags_EnterReturnsTrue))
                {
                    sceneObjects[i].name = renameBuf;
                    ImGui::CloseCurrentPopup();
                }
                
                if (ImGui::Button("Rename"))
                {
                    sceneObjects[i].name = renameBuf;
                    ImGui::CloseCurrentPopup();
                }
                
                ImGui::SameLine();
                if (ImGui::Button("Delete"))
                {
                    sceneObjects.erase(sceneObjects.begin() + i);
                    if (selectedObjectIdx == i) selectedObjectIdx = -1;
                    else if (selectedObjectIdx > i) selectedObjectIdx--;
                    ImGui::CloseCurrentPopup();
                    ImGui::EndPopup();
                    ImGui::PopID();
                    // If we delete the last item, loop might finish
                    // Decrement i so the next iteration checks the correct index (shifted)
                    i--; 
                    continue; 
                }
                ImGui::EndPopup();
            }
            ImGui::PopID();
        }
        
        // Context Menu for Adding Objects (Background)
        if (ImGui::BeginPopupContextWindow("SceneHierarchyContext", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
        {
            if (ImGui::MenuItem("Add Sphere"))
            {
                std::string name = "Sphere " + std::to_string(sceneObjects.size());
                sceneObjects.push_back(SceneObject(name, SPHERE, glm::vec3(0.0f, 0.0f, 0.0f)));
            }
            if (ImGui::MenuItem("Add Cube"))
            {
                std::string name = "Cube " + std::to_string(sceneObjects.size());
                sceneObjects.push_back(SceneObject(name, CUBE, glm::vec3(0.0f, 0.0f, 0.0f)));
            }
            if (ImGui::MenuItem("Add Plane"))
            {
                std::string name = "Plane " + std::to_string(sceneObjects.size());
                sceneObjects.push_back(SceneObject(name, PLANE, glm::vec3(0.0f, 0.0f, 0.0f)));
            }
            if (ImGui::MenuItem("Add Point Light"))
            {
                std::string name = "Point Light " + std::to_string(sceneObjects.size());
                sceneObjects.push_back(SceneObject(name, POINT_LIGHT, glm::vec3(0.0f, 5.0f, 0.0f)));
            }
            if (ImGui::MenuItem("Add Directional Light"))
            {
                std::string name = "Dir Light " + std::to_string(sceneObjects.size());
                sceneObjects.push_back(SceneObject(name, DIRECTIONAL_LIGHT, glm::vec3(0.0f, 0.0f, 0.0f)));
            }
            ImGui::EndPopup();
        }

        ImGui::Separator();
        ImGui::Spacing();
        
        // Global Settings
        ImGui::Text("Global Settings");
        ImGui::Separator();

        if (ImGui::CollapsingHeader("Post-Processing", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::SliderFloat("Exposure", &g_Exposure, 0.1f, 10.0f);
            ImGui::SliderFloat("Gamma", &g_Gamma, 0.1f, 4.0f);
            ImGui::Checkbox("Bloom", &g_Bloom);
            
            // Anti-Aliasing Controls
            const char* aaItems[] = { "None", "MSAA", "FXAA" };
            int currentAA = (int)g_AAMode;
            if (ImGui::Combo("Anti-Aliasing", &currentAA, aaItems, IM_ARRAYSIZE(aaItems))) {
                g_AAMode = (AntiAliasingMode)currentAA;
                // Reconfigure buffers immediately when mode changes
                mainRenderer.Resize(SCR_WIDTH, SCR_HEIGHT);
            }
            
            if (g_AAMode == AA_MSAA) {
                 int samples = g_MSAASamples;
                 // Limit samples to typical values (2, 4, 8) for stability
                 if (ImGui::SliderInt("MSAA Samples", &samples, 2, 8)) {
                     if (samples != g_MSAASamples) {
                         g_MSAASamples = samples;
                         mainRenderer.Resize(SCR_WIDTH, SCR_HEIGHT);
                     }
                 }
            }

            if (g_Bloom) {
                ImGui::Text("Bloom Settings");
                ImGui::DragFloat("Threshold", &g_BloomThresholdParam, 0.1f, 0.0f, 10.0f);
                ImGui::DragFloat("Intensity##Bloom", &g_BloomIntensityParam, 0.1f, 0.0f, 10.0f);
                ImGui::SliderInt("Blur Iterations", &g_BloomBlurIterations, 2, 50);
            }

            ImGui::Separator();
            ImGui::Text("Volumetric Fog");
            ImGui::Checkbox("Enable Fog", &g_UseVolumetricFog);
            if (g_UseVolumetricFog) {
                ImGui::ColorEdit3("Fog Color", &g_VolFogColor.x);
                ImGui::DragFloat("Density", &g_VolFogDensity, 0.001f, 0.0f, 1.0f);
                ImGui::DragFloat("Intensity##Fog", &g_VolFogIntensity, 0.01f, 0.0f, 10.0f);
                ImGui::DragFloat("Start Distance", &g_VolFogStartDistance, 0.1f, 0.0f, 200.0f);
                ImGui::DragFloat("Max Distance", &g_VolFogMaxDistance, 0.5f, 1.0f, 500.0f);
                ImGui::DragFloat("Height", &g_VolFogHeight, 0.1f, -50.0f, 50.0f);
                ImGui::DragFloat("Height Falloff", &g_VolFogHeightFalloff, 0.01f, 0.0f, 5.0f);
                ImGui::SliderInt("Steps", &g_VolFogSteps, 4, 96);
                ImGui::Separator();
                ImGui::Text("Fog Noise");
                ImGui::DragFloat("Noise Scale", &g_VolFogNoiseScale, 0.01f, 0.01f, 5.0f);
                ImGui::DragFloat("Noise Strength", &g_VolFogNoiseStrength, 0.01f, 0.0f, 2.0f);
                ImGui::DragFloat("Noise Speed", &g_VolFogNoiseSpeed, 0.01f, 0.0f, 5.0f);
                ImGui::DragFloat3("Wind Dir", &g_VolFogWindDir.x, 0.01f, -1.0f, 1.0f);
            }

            ImGui::Separator();
            ImGui::Text("Screen Space Reflection");
            ImGui::Checkbox("Enable SSR", &g_UseSSR);
            if (g_UseSSR) {
                ImGui::SliderFloat("SSR Intensity", &g_SSRIntensity, 0.0f, 1.0f);
                ImGui::SliderInt("SSR Max Steps", &g_SSRMaxSteps, 8, 256);
                ImGui::DragFloat("SSR Step Size", &g_SSRStepSize, 0.01f, 0.01f, 2.0f);
                ImGui::DragFloat("SSR Max Distance", &g_SSRMaxDistance, 0.5f, 1.0f, 200.0f);
                ImGui::DragFloat("SSR Thickness", &g_SSRThickness, 0.001f, 0.0001f, 0.1f);
                ImGui::DragFloat("SSR Ray Bias", &g_SSRRayBias, 0.001f, 0.0f, 1.0f);
                ImGui::DragFloat("SSR Fresnel Power", &g_SSRFresnelPower, 0.1f, 0.1f, 16.0f);
                ImGui::DragFloat("SSR Edge Fade", &g_SSREdgeFade, 0.01f, 0.01f, 0.5f);
            }
        }

        if (ImGui::CollapsingHeader("Environment", ImGuiTreeNodeFlags_DefaultOpen))
        {
            ImGui::SliderFloat("Ambient Intensity", &g_AmbientIntensity, 0.0f, 2.0f);
            
            ImGui::Separator();
            ImGui::Text("SSAO Settings");
            ImGui::Checkbox("Enable SSAO", &g_UseSSAO);
            if (g_UseSSAO) {
                ImGui::SliderInt("Kernel Size", &g_SSAOKernelSize, 16, 64);
                ImGui::SliderFloat("Radius", &g_SSAORadius, 0.1f, 5.0f);
                ImGui::SliderFloat("Bias", &g_SSAOBias, 0.001f, 0.5f);
                ImGui::SliderFloat("Power", &g_SSAOPower, 1.0f, 5.0f);
            }



            ImGui::Separator();
            ImGui::Text("Shadow Settings");
            const char* shadowItems[] = { "PCF", "PCSS" };
            int shadowMode = (int)g_ShadowMode;
            if (ImGui::Combo("Shadow Mode", &shadowMode, shadowItems, IM_ARRAYSIZE(shadowItems))) {
                g_ShadowMode = (ShadowMode)shadowMode;
            }

            if (g_ShadowMode == SHADOW_PCSS) {
                ImGui::SliderInt("PCSS Samples", &g_PCSSSampleCount, 4, 16);
                ImGui::DragFloat("PCSS Search Radius", &g_PCSSSearchRadius, 0.5f, 0.0f, 64.0f);
                ImGui::DragFloat("PCSS Light Size", &g_PCSSLightSize, 0.5f, 0.0f, 128.0f);
            }
        }
        
    }
    ImGui::End();

    // 3. Assets Panel (Bottom)
    // Position: Center Bottom (Between Sidebars)
    float bottomPanelHeight = workSize.y * 0.25f;
    ImGui::SetNextWindowPos(ImVec2(workPos.x + leftPanelWidth, workPos.y + workSize.y - bottomPanelHeight));
    ImGui::SetNextWindowSize(ImVec2(workSize.x - leftPanelWidth - rightPanelWidth, bottomPanelHeight));
    if (ImGui::Begin("Project", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse))
    {
        static std::string currentDir = "Resource";
        static bool dirInit = false;
        if (!dirInit) {
            // Prefer source directory (../Resource) over build directory copy (Resource)
            if (fs::exists("../Resource")) {
                currentDir = "../Resource";
            } else if (fs::exists("Resource")) {
                currentDir = "Resource";
            }
            dirInit = true;
        }

        if (fs::exists(currentDir)) {
            // Header with Refresh button
            if (ImGui::Button("Refresh")) {
                // Just trigger UI update
            }
            ImGui::SameLine();
            if (currentDir != "Resource" && currentDir != "../Resource") {
                if (ImGui::Button("..")) {
                    fs::path p(currentDir);
                    currentDir = p.parent_path().string();
                }
                ImGui::SameLine();
                ImGui::Text("%s", currentDir.c_str());
            } else {
                ImGui::Text("Resource/");
            }
            ImGui::Separator();

            float padding = 10.0f;
            float thumbnailSize = 64.0f;
            float cellSize = thumbnailSize + padding;
            float panelWidth = ImGui::GetContentRegionAvail().x;
            int columnCount = (int)(panelWidth / cellSize);
            if (columnCount < 1) columnCount = 1;

            if (ImGui::BeginTable("AssetTable", columnCount)) {
                for (const auto& entry : fs::directory_iterator(currentDir)) {
                    ImGui::TableNextColumn();
                    std::string filename = entry.path().filename().string();
                    std::string fullPath = entry.path().string();
                    
                    if (entry.is_directory()) {
                        ImGui::PushStyleColor(ImGuiCol_Button, (ImVec4)ImColor::HSV(0.1f, 0.6f, 0.6f));
                        if (ImGui::Button((filename + "/").c_str(), ImVec2(thumbnailSize, thumbnailSize))) {
                            currentDir = fullPath;
                        }
                        ImGui::PopStyleColor();
                    } else {
                        // File Type Logic
                        std::string ext = entry.path().extension().string();
                        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
                        
                        bool isImage = (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp" || ext == ".hdr" || ext == ".psd" || ext == ".gif");
                        unsigned int thumbID = 0;

                        if (isImage) {
                            if (g_TextureCache.find(fullPath) == g_TextureCache.end()) {
                                loadTexture(fullPath.c_str());
                            }
                            thumbID = g_TextureCache[fullPath];
                        }

                        if (thumbID != 0) {
                            ImGui::ImageButton(filename.c_str(), (ImTextureID)(intptr_t)thumbID, ImVec2(thumbnailSize, thumbnailSize));
                        } else {
                            // Icon Preview Logic
                            ImVec4 color = ImVec4(0.5f, 0.5f, 0.5f, 1.0f); // Default Grey
                            if (ext == ".obj" || ext == ".fbx" || ext == ".gltf" || ext == ".glb") color = ImVec4(0.8f, 0.6f, 0.2f, 1.0f); // Model (Orange)
                            else if (ext == ".glsl" || ext == ".vert" || ext == ".frag") color = ImVec4(0.2f, 0.7f, 0.2f, 1.0f); // Shader (Green)
                            else if (ext == ".scene") color = ImVec4(0.2f, 0.4f, 0.8f, 1.0f); // Scene (Blue)
                            else if (ext == ".cpp" || ext == ".h") color = ImVec4(0.2f, 0.2f, 0.6f, 1.0f); // Code (Dark Blue)
                            
                            ImGui::PushStyleColor(ImGuiCol_Button, color);
                            // Use extension as label for "Icon" feel
                            std::string label = ext.empty() ? "FILE" : ext.substr(1); // Remove dot
                            std::transform(label.begin(), label.end(), label.begin(), ::toupper);
                            
                            ImGui::Button(label.c_str(), ImVec2(thumbnailSize, thumbnailSize));
                            ImGui::PopStyleColor();
                        }
                        
                        // Drag and Drop Source
                        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                            ImGui::SetDragDropPayload("FILE_PATH", fullPath.c_str(), fullPath.length() + 1);
                            if (thumbID != 0) {
                                 ImGui::Image((ImTextureID)(intptr_t)thumbID, ImVec2(64, 64));
                            }
                            ImGui::Text("%s", filename.c_str()); // Preview
                            ImGui::EndDragDropSource();
                        }
                    }
                    ImGui::TextWrapped("%s", filename.c_str());
                }
                ImGui::EndTable();
            }
        } else {
            ImGui::Text("Resource directory not found!");
        }
    }
    ImGui::End();

    // Right Side Panel: Object Inspector
    ImGui::SetNextWindowPos(ImVec2(workPos.x + workSize.x - rightPanelWidth, workPos.y));
    ImGui::SetNextWindowSize(ImVec2(rightPanelWidth, workSize.y));
    
    if (ImGui::Begin("Inspector", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysVerticalScrollbar))
    {
        // Shared TextureSlot Lambda
        auto DrawTextureSlot = [](const char* label, unsigned int& texID, std::string& pathRef, float* param, bool isColor) {
            ImGui::PushID(label);
            ImGui::Text("%s", label);
            ImGui::Dummy(ImVec2(0.0f, 2.0f)); // Spacing
            
            bool clicked = false;
            bool dropped = false;

            // Image/Load Button
            if (texID != 0) {
                    ImTextureID tex = (ImTextureID)(intptr_t)texID;
                    if (ImGui::ImageButton("##img", tex, ImVec2(50, 50), ImVec2(0, 1), ImVec2(1, 0))) {
                        clicked = true;
                    }
            } else {
                    if (ImGui::Button("Load Map", ImVec2(50, 50))) {
                        clicked = true;
                    }
            }
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(texID ? "Click to change texture" : "Click to load texture");

            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("FILE_PATH")) {
                    std::string path = (const char*)payload->Data;
                    unsigned int newTex = loadTexture(path.c_str());
                    if (newTex) { texID = newTex; pathRef = path; }
                    dropped = true;
                }
                ImGui::EndDragDropTarget();
            }

            // Only open file dialog if clicked AND NOT just dropped
            if (clicked && !dropped) {
                std::string path = OpenFileDialog();
                if (!path.empty()) {
                    unsigned int newTex = loadTexture(path.c_str());
                    if (newTex) { texID = newTex; pathRef = path; }
                }
            }
            
            ImGui::SameLine();
            ImGui::BeginGroup();
            if (texID != 0) {
                if (ImGui::Button("Clear")) { texID = 0; pathRef = ""; }
            }
            
            if (param) {
                ImGui::Dummy(ImVec2(0.0f, 2.0f)); // Spacing
                ImGui::PushItemWidth(150);
                if (isColor) ImGui::ColorEdit3("##param", param);
                else ImGui::SliderFloat("##param", param, 0.0f, 1.0f);
                ImGui::PopItemWidth();
            }
            ImGui::EndGroup();
            ImGui::PopID();
            ImGui::Dummy(ImVec2(0.0f, 8.0f)); // Spacing
            ImGui::Separator();
            ImGui::Dummy(ImVec2(0.0f, 8.0f)); // Spacing
        };

        if (selectedObjectIdx >= 0 && selectedObjectIdx < sceneObjects.size())
        {
            SceneObject& obj = sceneObjects[selectedObjectIdx];
            ImGui::Text("Selected: %s", obj.name.c_str());
            ImGui::Separator();
            
            ImGui::Text("Transform");
            ImGui::DragFloat3("Position", (float*)&obj.position, 0.1f);
            ImGui::DragFloat3("Rotation", (float*)&obj.rotation, 0.5f);
            ImGui::DragFloat3("Scale", (float*)&obj.scale, 0.1f);
            ImGui::Separator();
            
            ImGui::Text("Geometry / Mesh");
            const char* typeNames[] = { "Sphere", "Cube", "External Model", "Point Light", "Directional Light" };
            ImGui::Text("Current Type: %s", typeNames[obj.type]);
            
            if (obj.type == MODEL)
            {
                if (!obj.modelPath.empty())
                    ImGui::TextWrapped("File: %s", obj.modelPath.c_str());
                else
                    ImGui::Text("No model loaded.");
            }

            if (obj.type == POINT_LIGHT || obj.type == DIRECTIONAL_LIGHT)
            {
                ImGui::Separator();
                ImGui::Text("Light Settings");
                ImGui::ColorEdit3("Light Color", (float*)&obj.lightColor);
                ImGui::DragFloat("Intensity", &obj.intensity, 0.1f, 0.0f, 100.0f); 
                
                if (obj.type == POINT_LIGHT)
                {
                    ImGui::DragFloat("Radius", &obj.radius, 0.5f, 1.0f, 1000.0f);
                }

                if (obj.type == DIRECTIONAL_LIGHT)
                {
                        ImGui::DragFloat3("Direction", (float*)&obj.direction, 0.05f, -1.0f, 1.0f);
                }
            }
            
            if (obj.type != POINT_LIGHT && obj.type != DIRECTIONAL_LIGHT) // Geometry Objects
            {
                if (ImGui::Button("Load External Model..."))
                {
                    std::string path = OpenFileDialog("Model Files\0*.obj;*.fbx;*.gltf;*.glb;*.dae;*.3ds\0All Files\0*.*\0");
                    if (!path.empty())
                    {
                        try {
                            // Load model
                            std::shared_ptr<Model> newModel = std::make_shared<Model>(path);
                            obj.modelPtr = newModel;
                            obj.type = MODEL;
                            obj.modelPath = path;
                            
                            // Optional: Reset scale if it was a tiny sphere before
                            if (obj.scale == glm::vec3(1.0f) || obj.scale == glm::vec3(0.5f)) {
                                obj.scale = glm::vec3(0.5f); // Good default for many models
                            }
                        } catch (...) {
                                std::cout << "Failed to load model: " << path << std::endl;
                        }
                    }
                }
            
                if (ImGui::BeginDragDropTarget()) {
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("FILE_PATH")) {
                        std::string path = (const char*)payload->Data;
                            try {
                            // Load model
                            std::shared_ptr<Model> newModel = std::make_shared<Model>(path);
                            obj.modelPtr = newModel;
                            obj.type = MODEL;
                            obj.modelPath = path;
                            
                            if (obj.scale == glm::vec3(1.0f) || obj.scale == glm::vec3(0.5f)) {
                                obj.scale = glm::vec3(0.5f); 
                            }
                        } catch (...) {
                                std::cout << "Failed to load model: " << path << std::endl;
                        }
                    }
                    ImGui::EndDragDropTarget();
                }
                
                // Option to revert to Sphere
                if (obj.type != SPHERE && obj.type != POINT_LIGHT && obj.type != DIRECTIONAL_LIGHT && ImGui::Button("Revert to Sphere"))
                {
                    obj.type = SPHERE;
                    obj.modelPtr = nullptr; // Shared ptr will auto-delete model if no other refs
                    obj.modelPath = "";
                }
                ImGui::Separator();

                if (obj.type == SPHERE || obj.type == MODEL || obj.type == CUBE)
                {
                    ImGui::Text("Material Settings");
                    const char* matTypeNames[] = { "PBR", "Blinn-Phong", "Transparent", "Toon" };
                    int currentMatType = (int)obj.material->type;
                    if (ImGui::Combo("Shader Type", &currentMatType, matTypeNames, IM_ARRAYSIZE(matTypeNames)))
                    {
                        obj.material->type = (MaterialType)currentMatType;
                    }
                    ImGui::Separator();

                    if (obj.material->type == TRANSPARENT_MATERIAL) {
                        ImGui::Text("Transparent Parameters");
                        ImGui::SliderFloat("Opacity", &obj.material->opacity, 0.0f, 1.0f);
                        ImGui::ColorEdit3("Color", (float*)&obj.material->albedo);
                        // Reuse PBR textures for now if needed, or just basic color
                    }
                    else if (obj.material->type == TOON)
                    {
                        ImGui::Text("Toon Parameters");
                        ImGui::SliderFloat("Threshold", &obj.material->toonThreshold, 0.0f, 1.0f);
                        
                        ImGui::Text("Specular");
                        ImGui::SliderFloat("Spec Size", &obj.material->toonSpecularSize, 0.001f, 1.0f);
                        ImGui::ColorEdit3("Spec Color", (float*)&obj.material->toonSpecularColor);
                        
                        ImGui::Text("Outline");
                        ImGui::SliderFloat("Width", &obj.material->toonOutlineWidth, 0.0f, 1.0f);
                        ImGui::ColorEdit3("Color", (float*)&obj.material->toonOutlineColor);

                        ImGui::Separator();
                        DrawTextureSlot("Albedo Map", obj.material->albedoMap, obj.material->albedoPath, (float*)&obj.material->albedo, true);
                    }

                    if (obj.material->type == PBR || obj.material->type == TRANSPARENT_MATERIAL)
                    {
                        ImGui::Text(obj.material->type == PBR ? "PBR Parameters" : "Surface Parameters");
                        ImGui::Dummy(ImVec2(0.0f, 5.0f)); 
                        
                        DrawTextureSlot("Albedo", obj.material->albedoMap, obj.material->albedoPath, (float*)&obj.material->albedo, true);
                        DrawTextureSlot("Normal", obj.material->normalMap, obj.material->normalPath, nullptr, false);
                        if (obj.material->normalMap != 0) {
                            ImGui::DragFloat("Normal Strength", &obj.material->normalStrength, 0.05f, 0.0f, 5.0f);
                            ImGui::Dummy(ImVec2(0.0f, 5.0f));
                        }
                        DrawTextureSlot("Metallic", obj.material->metallicMap, obj.material->metallicPath, &obj.material->metallic, false);
                        DrawTextureSlot("Roughness", obj.material->roughnessMap, obj.material->roughnessPath, &obj.material->roughness, false);
                        DrawTextureSlot("AO", obj.material->aoMap, obj.material->aoPath, &obj.material->ao, false);
                        
                        DrawTextureSlot("Height", obj.material->heightMap, obj.material->heightPath, nullptr, false);
                        if (obj.material->heightMap != 0) {
                            ImGui::Checkbox("Use Height Map", &obj.material->useHeightMap);
                            if (obj.material->useHeightMap) {
                                ImGui::DragFloat("Height Scale", &obj.material->heightScale, 0.005f, 0.0f, 0.2f);
                            }
                            ImGui::Dummy(ImVec2(0.0f, 5.0f));
                        }
                    }
                    else if (obj.material->type == BLINN_PHONG)
                    {
                            ImGui::Text("Blinn-Phong Parameters");
                            ImGui::Dummy(ImVec2(0.0f, 5.0f)); 
                            
                            DrawTextureSlot("Diffuse Map", obj.material->diffuseMap, obj.material->diffusePath, (float*)&obj.material->diffuseColor, true);
                            DrawTextureSlot("Normal Map", obj.material->bpNormalMap, obj.material->normalPath, nullptr, false);
                            
                            ImGui::Text("Shininess");
                            ImGui::DragFloat("##Shininess", &obj.material->shininess, 1.0f, 2.0f, 256.0f);
                            ImGui::Dummy(ImVec2(0.0f, 8.0f)); 
                    }
                }
            }
        }
    }
    ImGui::End();
}
