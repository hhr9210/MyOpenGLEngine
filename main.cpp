#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "include/Shader.h"
#include "include/Camera.h"
#include "include/MeshData.h"
#include "include/Model.h"

#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <map>
#include <cctype>
#include <memory> // For std::shared_ptr
#include <fstream>
#include <sstream>
#include <filesystem>
namespace fs = std::filesystem;

#define NOMINMAX
#include <windows.h>
#include <commdlg.h>

// Define SceneObject structure
enum ObjectType {
    SPHERE,
    CUBE,
    MODEL,
    POINT_LIGHT,
    DIRECTIONAL_LIGHT
};

enum MaterialType {
    PBR,
    BLINN_PHONG
};

struct SceneObject {
    std::string name;
    ObjectType type;
    glm::vec3 position;
    glm::vec3 rotation; // Euler angles in degrees
    glm::vec3 scale;
    
    // Material
    MaterialType materialType = PBR;

    // Light Params
    glm::vec3 lightColor = glm::vec3(50.0f); // High intensity for PBR
    float intensity = 1.0f; // Multiplier
    glm::vec3 direction = glm::vec3(-0.2f, -1.0f, -0.3f); // For Directional Light

    // PBR Material params
    glm::vec3 albedo;
    float metallic;
    float roughness;
    float ao;
    
    // Blinn-Phong Material params
    glm::vec3 diffuseColor;
    float shininess;
    unsigned int diffuseMap = 0;
    unsigned int bpNormalMap = 0;

    // Texture IDs (0 = no texture)
    unsigned int albedoMap = 0;
    unsigned int normalMap = 0;
    unsigned int metallicMap = 0;
    unsigned int roughnessMap = 0;
    unsigned int aoMap = 0;
    unsigned int heightMap = 0;

    // Texture Paths (for serialization)
    std::string albedoPath;
    std::string normalPath;
    std::string metallicPath;
    std::string roughnessPath;
    std::string aoPath;
    std::string heightPath;
    std::string diffusePath; // For Blinn-Phong

    float normalStrength = 1.0f; // Multiplier for normal mapping intensity
    float heightScale = 0.05f;   // Scale for parallax mapping
    bool useHeightMap = false;

    // For external model
    std::shared_ptr<Model> modelPtr = nullptr;
    std::string modelPath; // Store path for UI display
    
    // Constructor for convenience
    SceneObject(std::string n, ObjectType t, glm::vec3 pos, glm::vec3 sc = glm::vec3(1.0f)) 
        : name(n), type(t), position(pos), rotation(0.0f), scale(sc), 
          albedo(0.5f, 0.0f, 0.0f), metallic(0.5f), roughness(0.5f), ao(1.0f),
          diffuseColor(0.5f, 0.5f, 0.5f), shininess(32.0f) {
              if (t == POINT_LIGHT) {
                  lightColor = glm::vec3(50.0f);
                  scale = glm::vec3(0.2f); // Visual scale
              } else if (t == DIRECTIONAL_LIGHT) {
                  lightColor = glm::vec3(5.0f); // Sun brightness
              }
          }
};

// Helper for file dialog
std::string OpenFileDialog(const char* filter = "Image Files\0*.png;*.jpg;*.jpeg;*.bmp;*.tga\0All Files\0*.*\0")
{
    OPENFILENAMEA ofn;
    CHAR szFile[260] = { 0 };
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL; 
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = filter;
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = NULL;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = NULL;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn) == TRUE)
    {
        return std::string(ofn.lpstrFile);
    }
    return "";
}

std::string SaveFileDialog(const char* filter = "Scene Files\0*.scene\0All Files\0*.*\0")
{
    OPENFILENAMEA ofn;
    CHAR szFile[260] = { 0 };
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = NULL; 
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = filter;
    ofn.nFilterIndex = 1;
    ofn.lpstrDefExt = "scene";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

    if (GetSaveFileNameA(&ofn) == TRUE)
    {
        return std::string(ofn.lpstrFile);
    }
    return "";
}

// Forward Declarations
void NewScene();
void SaveScene(const std::string& path);
void LoadScene(const std::string& path);

#define STB_IMAGE_IMPLEMENTATION
#include "include/stb_image.h"

#include "imgui.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

// UI globals
float g_Exposure = 1.0f;
float g_Gamma = 2.2f;
bool g_Bloom = true;
bool g_FXAA = true;
float g_AmbientIntensity = 0.082f;
float g_BloomThresholdParam = 0.1f;
float g_BloomIntensityParam = 0.05f;
int g_BloomBlurIterations = 3;
bool g_CursorEnabled = true; // false = Camera Mode (Mouse captured), true = UI Mode (Mouse free)
    
    // PBR globals
glm::vec3 g_Albedo = glm::vec3(0.5f, 0.0f, 0.0f);
float g_Metallic = 0.5f;
float g_Roughness = 0.5f;
float g_AO = 1.0f;

// Model loading (Placeholder for now)
// Model* g_ExternalModel = nullptr; // Removed global model ptr
// bool g_ShowExternalModel = false; // Removed global toggle
// char g_ModelPath[256] = "Resource/Models/backpack/backpack.obj"; // Removed global path

// lights
// Moved to SceneObjects, removing global arrays
// Keep Shadow & Directional Light globals for now to avoid breaking existing code immediately, 
// but they will be overwritten by scene objects in render loop.
unsigned int depthMapFBO;
unsigned int depthMap;
const unsigned int SHADOW_WIDTH = 2048, SHADOW_HEIGHT = 2048;

// Scene Management
std::vector<SceneObject> sceneObjects;
int selectedObjectIdx = -1;
std::string g_CurrentScenePath = "";
std::map<std::string, unsigned int> g_TextureCache;

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow *window);
unsigned int loadCubemap(std::vector<std::string> faces);
unsigned int loadTexture(char const * path);

// settings
unsigned int SCR_WIDTH = 1600;
unsigned int SCR_HEIGHT = 900;

// Framebuffer Globals
unsigned int framebuffer = 0;
unsigned int colorBuffers[2] = {0, 0};
unsigned int rbo = 0;
unsigned int pingpongFBO[2] = {0, 0};
unsigned int pingpongColorbuffers[2] = {0, 0};

// camera
Camera camera(glm::vec3(0.0f, 1.0f, 5.0f));
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
bool firstMouse = true;

// timing
float deltaTime = 0.0f;
float lastFrame = 0.0f;

unsigned int loadTexture(char const * path);

void ConfigureFramebuffers(int width, int height) {
    SCR_WIDTH = width;
    SCR_HEIGHT = height;

    // Main Framebuffer
    if (framebuffer == 0) {
        glGenFramebuffers(1, &framebuffer);
        glGenTextures(2, colorBuffers);
        glGenRenderbuffers(1, &rbo);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);

    for (unsigned int i = 0; i < 2; i++)
    {
        glBindTexture(GL_TEXTURE_2D, colorBuffers[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, width, height, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, colorBuffers[i], 0);
    }

    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbo);

    unsigned int attachments[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glDrawBuffers(2, attachments);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cout << "Framebuffer not complete!" << std::endl;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // PingPong Framebuffers
    if (pingpongFBO[0] == 0) {
        glGenFramebuffers(2, pingpongFBO);
        glGenTextures(2, pingpongColorbuffers);
    }

    for (unsigned int i = 0; i < 2; i++)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[i]);
        glBindTexture(GL_TEXTURE_2D, pingpongColorbuffers[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, width, height, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingpongColorbuffers[i], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cout << "PingPong Framebuffer not complete!" << std::endl;
    }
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
    g_FXAA = true;
    g_BloomThresholdParam = 0.1f;
    g_BloomIntensityParam = 0.05f;
    g_BloomBlurIterations = 3;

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
    out << "FXAA " << g_FXAA << "\n";

    for (const auto& obj : sceneObjects) {
        out << "Object\n";
        out << "Name " << obj.name << "\n";
        out << "Type " << obj.type << "\n";
        out << "Pos " << obj.position.x << " " << obj.position.y << " " << obj.position.z << "\n";
        out << "Rot " << obj.rotation.x << " " << obj.rotation.y << " " << obj.rotation.z << "\n";
        out << "Scale " << obj.scale.x << " " << obj.scale.y << " " << obj.scale.z << "\n";
        
        out << "MatType " << obj.materialType << "\n";
        
        if (obj.type == DIRECTIONAL_LIGHT || obj.type == POINT_LIGHT) {
             out << "LightColor " << obj.lightColor.x << " " << obj.lightColor.y << " " << obj.lightColor.z << "\n";
             out << "Intensity " << obj.intensity << "\n";
             if (obj.type == DIRECTIONAL_LIGHT) {
                 out << "Direction " << obj.direction.x << " " << obj.direction.y << " " << obj.direction.z << "\n";
             }
        }

        if (obj.materialType == PBR) {
            out << "Albedo " << obj.albedo.x << " " << obj.albedo.y << " " << obj.albedo.z << "\n";
            out << "Metallic " << obj.metallic << "\n";
            out << "Roughness " << obj.roughness << "\n";
            out << "AO " << obj.ao << "\n";
            // Texture Paths
            if (!obj.albedoPath.empty()) out << "AlbedoPath " << obj.albedoPath << "\n";
            if (!obj.normalPath.empty()) out << "NormalPath " << obj.normalPath << "\n";
            if (!obj.metallicPath.empty()) out << "MetallicPath " << obj.metallicPath << "\n";
            if (!obj.roughnessPath.empty()) out << "RoughnessPath " << obj.roughnessPath << "\n";
            if (!obj.aoPath.empty()) out << "AOPath " << obj.aoPath << "\n";
        } else {
            out << "Diffuse " << obj.diffuseColor.x << " " << obj.diffuseColor.y << " " << obj.diffuseColor.z << "\n";
            out << "Shininess " << obj.shininess << "\n";
            if (!obj.diffusePath.empty()) out << "DiffusePath " << obj.diffusePath << "\n";
            if (!obj.normalPath.empty()) out << "NormalPath " << obj.normalPath << "\n"; 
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
        else if (key == "FXAA") ss >> g_FXAA;
        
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
            else if (key == "MatType") { int t; ss >> t; currentObj->materialType = (MaterialType)t; }
            
            else if (key == "LightColor") ss >> currentObj->lightColor.x >> currentObj->lightColor.y >> currentObj->lightColor.z;
            else if (key == "Intensity") ss >> currentObj->intensity;
            else if (key == "Direction") ss >> currentObj->direction.x >> currentObj->direction.y >> currentObj->direction.z;

            else if (key == "Albedo") ss >> currentObj->albedo.x >> currentObj->albedo.y >> currentObj->albedo.z;
            else if (key == "Metallic") ss >> currentObj->metallic;
            else if (key == "Roughness") ss >> currentObj->roughness;
            else if (key == "AO") ss >> currentObj->ao;
            
            else if (key == "Diffuse") ss >> currentObj->diffuseColor.x >> currentObj->diffuseColor.y >> currentObj->diffuseColor.z;
            else if (key == "Shininess") ss >> currentObj->shininess;

            // Texture Loading
            else if (key == "AlbedoPath") { std::string p; std::getline(ss, p); if(!p.empty()) { currentObj->albedoPath = p.substr(1); currentObj->albedoMap = loadTexture(currentObj->albedoPath.c_str()); } }
            else if (key == "NormalPath") { std::string p; std::getline(ss, p); if(!p.empty()) { currentObj->normalPath = p.substr(1); currentObj->normalMap = loadTexture(currentObj->normalPath.c_str()); if(currentObj->materialType == BLINN_PHONG) currentObj->bpNormalMap = currentObj->normalMap; } }
            else if (key == "MetallicPath") { std::string p; std::getline(ss, p); if(!p.empty()) { currentObj->metallicPath = p.substr(1); currentObj->metallicMap = loadTexture(currentObj->metallicPath.c_str()); } }
            else if (key == "RoughnessPath") { std::string p; std::getline(ss, p); if(!p.empty()) { currentObj->roughnessPath = p.substr(1); currentObj->roughnessMap = loadTexture(currentObj->roughnessPath.c_str()); } }
            else if (key == "AOPath") { std::string p; std::getline(ss, p); if(!p.empty()) { currentObj->aoPath = p.substr(1); currentObj->aoMap = loadTexture(currentObj->aoPath.c_str()); } }
            else if (key == "DiffusePath") { std::string p; std::getline(ss, p); if(!p.empty()) { currentObj->diffusePath = p.substr(1); currentObj->albedoMap = loadTexture(currentObj->diffusePath.c_str()); } } // Reuse albedoMap for diffuse

            else if (key == "ModelPath") {
                std::string p; std::getline(ss, p);
                if (!p.empty()) {
                    currentObj->modelPath = p.substr(1);
                    currentObj->modelPtr = std::make_shared<Model>(currentObj->modelPath);
                }
            }
        }
    }
}

int main()
{
    // glfw: initialize and configure
    // ------------------------------
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // glfw window creation
    // --------------------
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "OpenGL Renderer", NULL, NULL);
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

    // tell GLFW to capture our mouse
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsDark();

    // Font Loading
    io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\segoeui.ttf", 18.0f);
    
    // Style Tweaks
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 5.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 5.0f;
    style.ScrollbarRounding = 5.0f;
    style.GrabRounding = 5.0f;
    style.TabRounding = 5.0f;
    style.FramePadding = ImVec2(8.0f, 4.0f);
    style.ItemSpacing = ImVec2(8.0f, 4.0f);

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

    // configure global opengl state
    // -----------------------------
    glEnable(GL_DEPTH_TEST);

    // build and compile our shader zprogram
    // ------------------------------------
    Shader bpShader("shaders/blinn_phong_vs.glsl", "shaders/blinn_phong_fs.glsl");
    Shader pbrShader("shaders/pbr_vs.glsl", "shaders/pbr_fs.glsl");
    Shader skyboxShader("shaders/skybox_vs.glsl", "shaders/skybox_fs.glsl");
    Shader screenShader("shaders/screen_vs.glsl", "shaders/screen_fs.glsl");
    Shader blurShader("shaders/screen_vs.glsl", "shaders/blur_fs.glsl");
    Shader simpleDepthShader("shaders/shadow_depth_vs.glsl", "shaders/shadow_depth_fs.glsl");

    pbrShader.use();
    pbrShader.setInt("albedoMap", 0);
    pbrShader.setInt("normalMap", 1);
    pbrShader.setInt("metallicMap", 2);
    pbrShader.setInt("roughnessMap", 3);
    pbrShader.setInt("aoMap", 4);
    pbrShader.setInt("shadowMap", 5);
    pbrShader.setInt("skybox", 6);

    bpShader.use();
    bpShader.setInt("shadowMap", 5); // Use texture unit 5 for shadow map
    bpShader.setInt("skybox", 6);

    skyboxShader.use();
    skyboxShader.setInt("skybox", 0);

    // load cubemap
    std::vector<std::string> faces
    {
        "Resource/Texture/Cubemap/px.png",
        "Resource/Texture/Cubemap/nx.png",
        "Resource/Texture/Cubemap/py.png",
        "Resource/Texture/Cubemap/ny.png",
        "Resource/Texture/Cubemap/pz.png",
        "Resource/Texture/Cubemap/nz.png"
    };
    unsigned int cubemapTexture = loadCubemap(faces);

    // Load PBR Textures
    stbi_set_flip_vertically_on_load(true);
    unsigned int commonAlbedo = loadTexture("Resource/Texture/PBR/albedo.png");
    unsigned int commonNormal = loadTexture("Resource/Texture/PBR/normal.png");
    unsigned int commonMetallic = loadTexture("Resource/Texture/PBR/metallic.png");
    // unsigned int commonRoughness = loadTexture("Resource/Texture/PBR/roughness.png");
    unsigned int commonRoughness = 0; // File missing, set to 0
    unsigned int commonAO = loadTexture("Resource/Texture/PBR/ao.png");
    stbi_set_flip_vertically_on_load(false); // Reset for other textures if needed

    // Initialize Scene Objects
    // sceneObjects vector is global now, so we don't redeclare it
    
    // Add multiple spheres with different parameters
    SceneObject sphere1("Sphere 1 (Textured)", SPHERE, glm::vec3(-2.0f, 1.0f, 0.0f));
    sphere1.albedo = glm::vec3(1.0f, 1.0f, 1.0f); // White base for texture
    sphere1.metallic = 0.9f;
    sphere1.roughness = 0.1f;
    // Assign textures to sphere 1
    sphere1.albedoMap = commonAlbedo;
    sphere1.normalMap = commonNormal;
    sphere1.metallicMap = commonMetallic;
    sphere1.roughnessMap = commonRoughness;
    sphere1.aoMap = commonAO;
    sceneObjects.push_back(sphere1);
    
    SceneObject sphere2("Sphere 2 (Plastic Red)", SPHERE, glm::vec3(0.0f, 1.0f, 0.0f));
    sphere2.albedo = glm::vec3(1.0f, 0.0f, 0.0f);
    sphere2.metallic = 0.0f;
    sphere2.roughness = 0.5f;
    sceneObjects.push_back(sphere2);
    
    SceneObject sphere3("Sphere 3 (Rough Gold)", SPHERE, glm::vec3(2.0f, 1.0f, 0.0f));
    sphere3.albedo = glm::vec3(1.0f, 0.8f, 0.1f);
    sphere3.metallic = 1.0f;
    sphere3.roughness = 0.8f;
    sceneObjects.push_back(sphere3);

    // Add Floor
    SceneObject floor("Floor", CUBE, glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(10.0f, 0.1f, 10.0f));
    floor.albedo = glm::vec3(0.5f, 0.5f, 0.5f); // Grey floor
    floor.diffuseColor = glm::vec3(0.5f, 0.5f, 0.5f);
    floor.materialType = BLINN_PHONG; // Default floor to Blinn-Phong to match original look
    floor.metallic = 0.0f;
    floor.roughness = 0.8f;
    sceneObjects.push_back(floor);

    // Add Lights
    SceneObject sun("Sun (Directional)", DIRECTIONAL_LIGHT, glm::vec3(0.0f));
    sun.direction = glm::vec3(-0.2f, -1.0f, -0.3f);
    sun.lightColor = glm::vec3(2.0f, 2.0f, 2.0f); // Reduced intensity from 5.0 to 2.0
    sceneObjects.push_back(sun);

    // Default point light removed as requested
    /*
    SceneObject pointLight1("Point Light 1", POINT_LIGHT, glm::vec3(-10.0f, 10.0f, 10.0f));
    pointLight1.lightColor = glm::vec3(300.0f);
    sceneObjects.push_back(pointLight1);
    */

    // Selected Object Index (-1 means none)
    selectedObjectIdx = 0;

    // Configure Depth Map FBO
    glGenFramebuffers(1, &depthMapFBO);
    glGenTextures(1, &depthMap);
    glBindTexture(GL_TEXTURE_2D, depthMap);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0, 1.0, 1.0, 1.0 };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMap, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // framebuffer configuration
    // -------------------------
    unsigned int framebuffer;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    // create 2 floating point color buffers (1 for normal rendering, other for brightness threshold values)
    unsigned int colorBuffers[2];
    glGenTextures(2, colorBuffers);
    for (unsigned int i = 0; i < 2; i++)
    {
        glBindTexture(GL_TEXTURE_2D, colorBuffers[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);  // we clamp to the edge as the blur filter would otherwise sample repeated texture values!
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        // attach texture to framebuffer
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, colorBuffers[i], 0);
    }
    // create and attach depth buffer (renderbuffer)
    unsigned int rbo;
    glGenRenderbuffers(1, &rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, SCR_WIDTH, SCR_HEIGHT);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rbo);
    // tell opengl which color attachments we'll use (of this framebuffer) for rendering 
    unsigned int attachments[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glDrawBuffers(2, attachments);
    // finally check if framebuffer is complete
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cout << "Framebuffer not complete!" << std::endl;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // ping-pong-framebuffer for blurring
    unsigned int pingpongFBO[2];
    unsigned int pingpongColorbuffers[2];
    glGenFramebuffers(2, pingpongFBO);
    glGenTextures(2, pingpongColorbuffers);
    for (unsigned int i = 0; i < 2; i++)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[i]);
        glBindTexture(GL_TEXTURE_2D, pingpongColorbuffers[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, SCR_WIDTH, SCR_HEIGHT, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); // we clamp to the edge as the blur filter would otherwise sample repeated texture values!
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pingpongColorbuffers[i], 0);
        // also check if framebuffers are complete (no need for depth buffer)
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cout << "Framebuffer not complete!" << std::endl;
    }

    screenShader.use();
    screenShader.setInt("screenTexture", 0);
    screenShader.setInt("bloomBlur", 1);
    blurShader.use();
    blurShader.setInt("image", 0);

    // render loop
    // -----------
    while (!glfwWindowShouldClose(window))
    {
        processInput(window);

        // per-frame time logic
        // --------------------
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGuiIO& io = ImGui::GetIO();
        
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
                    ImGui::Checkbox("Anti-Aliasing (FXAA)", &g_FXAA);
                    if (g_Bloom) {
                        ImGui::Text("Bloom Settings");
                        ImGui::DragFloat("Threshold", &g_BloomThresholdParam, 0.1f, 0.0f, 10.0f);
                        ImGui::DragFloat("Intensity", &g_BloomIntensityParam, 0.1f, 0.0f, 10.0f);
                        ImGui::SliderInt("Blur Iterations", &g_BloomBlurIterations, 2, 50);
                    }
                }

                if (ImGui::CollapsingHeader("Environment", ImGuiTreeNodeFlags_DefaultOpen))
                {
                    ImGui::SliderFloat("Ambient Intensity", &g_AmbientIntensity, 0.0f, 2.0f);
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
                // Fix: Point to the actual source directory for resources, or ensure build dir is synced.
                // Assuming 'Resource' folder is in the project root, and executable is in cmake-build-debug
                // So we go up one level from execution dir.
                // However, user said "put in Resource folder", implying the one they see in VSCode.
                // Let's try to detect if "Resource" exists, if not try "../Resource".
                
                static std::string currentDir = "Resource";
                static bool dirInit = false;
                if (!dirInit) {
                    // Prefer source directory (../Resource) over build directory copy (Resource)
                    // This ensures we see new files added to the source project immediately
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
                        // Just trigger UI update, directory iterator is fresh every frame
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
                // Shared TextureSlot Lambda (Defined here to be available for all types)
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
                            const char* matTypeNames[] = { "PBR", "Blinn-Phong" };
                            int currentMatType = (int)obj.materialType;
                            if (ImGui::Combo("Shader Type", &currentMatType, matTypeNames, IM_ARRAYSIZE(matTypeNames)))
                            {
                                obj.materialType = (MaterialType)currentMatType;
                            }
                            ImGui::Separator();

                            if (obj.materialType == PBR)
                            {
                                ImGui::Text("PBR Parameters");
                                ImGui::Dummy(ImVec2(0.0f, 5.0f)); 
                                
                                DrawTextureSlot("Albedo", obj.albedoMap, obj.albedoPath, (float*)&obj.albedo, true);
                                DrawTextureSlot("Normal", obj.normalMap, obj.normalPath, nullptr, false);
                                if (obj.normalMap != 0) {
                                    ImGui::DragFloat("Normal Strength", &obj.normalStrength, 0.05f, 0.0f, 5.0f);
                                    ImGui::Dummy(ImVec2(0.0f, 5.0f));
                                }
                                DrawTextureSlot("Metallic", obj.metallicMap, obj.metallicPath, &obj.metallic, false);
                                DrawTextureSlot("Roughness", obj.roughnessMap, obj.roughnessPath, &obj.roughness, false);
                                DrawTextureSlot("AO", obj.aoMap, obj.aoPath, &obj.ao, false);
                                
                                DrawTextureSlot("Height", obj.heightMap, obj.heightPath, nullptr, false);
                                if (obj.heightMap != 0) {
                                    ImGui::Checkbox("Use Height Map", &obj.useHeightMap);
                                    if (obj.useHeightMap) {
                                        ImGui::DragFloat("Height Scale", &obj.heightScale, 0.005f, 0.0f, 0.2f);
                                    }
                                    ImGui::Dummy(ImVec2(0.0f, 5.0f));
                                }
                            }
                            else if (obj.materialType == BLINN_PHONG)
                            {
                                    ImGui::Text("Blinn-Phong Parameters");
                                    ImGui::Dummy(ImVec2(0.0f, 5.0f)); 
                                    
                                    DrawTextureSlot("Diffuse Map", obj.diffuseMap, obj.diffusePath, (float*)&obj.diffuseColor, true);
                                    DrawTextureSlot("Normal Map", obj.bpNormalMap, obj.normalPath, nullptr, false);
                                    
                                    ImGui::Text("Shininess");
                                    ImGui::DragFloat("##Shininess", &obj.shininess, 1.0f, 2.0f, 256.0f);
                                    ImGui::Dummy(ImVec2(0.0f, 8.0f)); 
                            }
                        }
                    }
                }
            }
            ImGui::End();

            // Render Logic with Lights
            // ---------------------------------------------------------
            // 1. Gather Lights
            std::vector<glm::vec3> currentLightPositions;
            std::vector<glm::vec3> currentLightColors;
            glm::vec3 currentDirLightDirection = glm::vec3(-0.2f, -1.0f, -0.3f); // Default
            glm::vec3 currentDirLightColor = glm::vec3(0.0f); // Default off if none found

            for (const auto& obj : sceneObjects)
            {
                if (obj.type == POINT_LIGHT)
                {
                    if (currentLightPositions.size() < 4) {
                        currentLightPositions.push_back(obj.position);
                        currentLightColors.push_back(obj.lightColor * obj.intensity);
                    }
                }
                else if (obj.type == DIRECTIONAL_LIGHT)
                {
                    // Use the first directional light found
                    currentDirLightDirection = obj.direction;
                    currentDirLightColor = obj.lightColor * obj.intensity;
                }
            }

            // Fill remaining slots if < 4
            while (currentLightPositions.size() < 4) {
                currentLightPositions.push_back(glm::vec3(0.0f));
                currentLightColors.push_back(glm::vec3(0.0f));
            }


            // 1. Render depth of scene to texture (from light's perspective)
            // --------------------------------------------------------------
            glm::mat4 lightProjection, lightView;
            glm::mat4 lightSpaceMatrix;
            float near_plane = 1.0f, far_plane = 20.0f;
            lightProjection = glm::ortho(-10.0f, 10.0f, -10.0f, 10.0f, near_plane, far_plane);
            
            // Use currentDirLightDirection for shadow map
            glm::vec3 shadowLightPos = -glm::normalize(currentDirLightDirection) * 10.0f; 
            
            lightView = glm::lookAt(shadowLightPos, glm::vec3(0.0f), glm::vec3(0.0, 1.0, 0.0));
            lightSpaceMatrix = lightProjection * lightView;
            // render scene from light's point of view
            simpleDepthShader.use();
            simpleDepthShader.setMat4("lightSpaceMatrix", lightSpaceMatrix);

            glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
            glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
                glClear(GL_DEPTH_BUFFER_BIT);
                glEnable(GL_CULL_FACE);
                glCullFace(GL_FRONT);
                // Render Scene Objects for Shadow Map
                for (auto& obj : sceneObjects)
                {
                    // Don't render lights into shadow map (unless they have geometry?)
                    if (obj.type == POINT_LIGHT || obj.type == DIRECTIONAL_LIGHT) continue;

                    glm::mat4 model = glm::mat4(1.0f);
                    model = glm::translate(model, obj.position);
                    model = glm::rotate(model, glm::radians(obj.rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
                    model = glm::rotate(model, glm::radians(obj.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
                    model = glm::rotate(model, glm::radians(obj.rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
                    model = glm::scale(model, obj.scale);
                    simpleDepthShader.setMat4("model", model);
                    
                    if (obj.type == SPHERE) MeshData::renderSphere();
                    else if (obj.type == CUBE) MeshData::renderCube();
                    else if (obj.type == MODEL && obj.modelPtr) obj.modelPtr->Draw(simpleDepthShader);
                }
                glCullFace(GL_BACK); 
                glDisable(GL_CULL_FACE);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);

            // reset viewport
            glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            // 2. Render scene as normal 
            // -------------------------
            glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);

            glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
            glm::mat4 view = camera.GetViewMatrix();
            
            // Set Uniforms for both shaders
            Shader* shaders[] = { &pbrShader, &bpShader };
            for (Shader* s : shaders)
            {
                s->use();
                s->setMat4("projection", projection);
                s->setMat4("view", view);
                s->setVec3("camPos", camera.Position);
                if (s == &bpShader) s->setVec3("viewPos", camera.Position); // BlinnPhong needs this
                
                // Lights
                for (int i = 0; i < 4; ++i) {
                     s->setVec3("lightPositions[" + std::to_string(i) + "]", currentLightPositions[i]);
                     s->setVec3("lightColors[" + std::to_string(i) + "]", currentLightColors[i]);
                }
                s->setVec3("dirLightDirection", currentDirLightDirection);
                s->setVec3("dirLightColor", currentDirLightColor);
                s->setFloat("ambientIntensity", g_AmbientIntensity);
                s->setFloat("bloomThreshold", g_BloomThresholdParam);
                s->setMat4("lightSpaceMatrix", lightSpaceMatrix);
                
                glActiveTexture(GL_TEXTURE10); // Slot 10 for shadow map
                glBindTexture(GL_TEXTURE_2D, depthMap);
                s->setInt("shadowMap", 10);
                
                // Bind Skybox for reflection
                glActiveTexture(GL_TEXTURE11);
                glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTexture);
                s->setInt("skybox", 11);
            }

            // Render Objects
            for (auto& obj : sceneObjects)
            {
                glm::mat4 model = glm::mat4(1.0f);
                model = glm::translate(model, obj.position);
                model = glm::rotate(model, glm::radians(obj.rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
                model = glm::rotate(model, glm::radians(obj.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
                model = glm::rotate(model, glm::radians(obj.rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
                model = glm::scale(model, obj.scale);

                if (obj.type == POINT_LIGHT)
                {
                    // Render visual representation (unlit sphere using PBR with 0 metallic/roughness and high albedo)
                    /*
                    pbrShader.use();
                    pbrShader.setMat4("model", model);
                    pbrShader.setVec3("albedo", glm::clamp(obj.lightColor, 0.0f, 1.0f)); 
                    pbrShader.setFloat("metallic", 0.0f);
                    pbrShader.setFloat("roughness", 1.0f);
                    pbrShader.setFloat("ao", 1.0f);
                    
                    pbrShader.setInt("useAlbedoMap", 0);
                    pbrShader.setInt("useNormalMap", 0);
                    pbrShader.setInt("useMetallicMap", 0);
                    pbrShader.setInt("useRoughnessMap", 0);
                    pbrShader.setInt("useAOMap", 0);
                    
                    MeshData::renderSphere();
                    */
                    // Skip 3D rendering, handled in 2D Overlay pass
                    continue; 
                }
                else if (obj.type == DIRECTIONAL_LIGHT)
                {
                    continue;
                }

                // Normal Geometry Rendering
                Shader* currentShader = (obj.materialType == PBR) ? &pbrShader : &bpShader;
                currentShader->use();
                currentShader->setMat4("model", model);
                currentShader->setMat3("normalMatrix", glm::transpose(glm::inverse(glm::mat3(model))));

                if (obj.materialType == PBR)
                    {
                         glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, obj.albedoMap);
                         glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, obj.normalMap);
                         glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, obj.metallicMap);
                         glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, obj.roughnessMap);
                         glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, obj.aoMap);
                         glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, obj.heightMap);

                         pbrShader.setVec3("albedo", obj.albedo);
                         pbrShader.setFloat("metallic", obj.metallic);
                         pbrShader.setFloat("roughness", obj.roughness);
                         pbrShader.setFloat("ao", obj.ao);
                         
                         pbrShader.setInt("useAlbedoMap", obj.albedoMap != 0);
                         pbrShader.setInt("useNormalMap", obj.normalMap != 0);
                         pbrShader.setInt("useMetallicMap", obj.metallicMap != 0);
                         pbrShader.setInt("useRoughnessMap", obj.roughnessMap != 0);
                         pbrShader.setInt("useAOMap", obj.aoMap != 0);
                         
                         pbrShader.setInt("useHeightMap", obj.useHeightMap && obj.heightMap != 0);
                         pbrShader.setFloat("heightScale", obj.heightScale);
                         pbrShader.setFloat("normalStrength", obj.normalStrength);
                         pbrShader.setInt("heightMap", 5);
                    }
                else // BLINN_PHONG
                {
                    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, obj.diffuseMap);
                    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, obj.bpNormalMap);
                    
                    bpShader.setVec3("objectColor", obj.diffuseColor);
                    bpShader.setFloat("shininess", obj.shininess);
                    bpShader.setInt("useDiffuseMap", obj.diffuseMap != 0);
                    bpShader.setInt("useNormalMap", obj.bpNormalMap != 0);
                    bpShader.setInt("usePattern", 0); 
                }

                if (obj.type == SPHERE) MeshData::renderSphere();
                else if (obj.type == CUBE) MeshData::renderCube();
                else if (obj.type == MODEL && obj.modelPtr) obj.modelPtr->Draw(*currentShader);
            }

        // 3. Render Skybox
        glDepthFunc(GL_LEQUAL);
        skyboxShader.use();
        view = glm::mat4(glm::mat3(camera.GetViewMatrix())); // remove translation from the view matrix
        projection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        skyboxShader.setMat4("view", view);
        skyboxShader.setMat4("projection", projection);
        skyboxShader.setFloat("bloomThreshold", g_BloomThresholdParam);
        // skybox cube
        glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTexture);
        MeshData::renderSkyboxCube();
        glDepthFunc(GL_LESS);

        // 2. blur bright fragments with two-pass Gaussian Blur
        bool horizontal = true, first_iteration = true;
        unsigned int amount = g_BloomBlurIterations;
        blurShader.use();
        glActiveTexture(GL_TEXTURE0); // 确保在绑定纹理前激活 Texture Unit 0
        for (unsigned int i = 0; i < amount; i++)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, pingpongFBO[horizontal]);
            blurShader.setInt("horizontal", horizontal);
            
            // 绑定到 Texture Unit 0，因为 blurShader 里 image 默认为 0
            glBindTexture(GL_TEXTURE_2D, first_iteration ? colorBuffers[1] : pingpongColorbuffers[!horizontal]); 
            
            MeshData::renderQuad();
            horizontal = !horizontal;
            if (first_iteration)
                first_iteration = false;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // 3. now render floating point color buffer to 2D quad and tonemap HDR colors to default framebuffer's (clamped) color range
        // Instead of rendering to default framebuffer (0), we render to a new framebuffer or keep it in a texture for ImGui
        // But user wants "render a 1920*1080 scaled in the center area without UI"
        // We can use ImGui::GetWindowDrawList()->AddImage() in a central invisible window, OR just use glViewport to render to the specific screen area.
        // However, since we are using ImGui docking-like manual layout, the "center area" is just background.
        // If we render to the default framebuffer, we need to set the glViewport to the center area.
        
        // Calculate Center Area
        // (Variables already declared at start of frame)
        float mainAreaHeight = workSize.y - bottomPanelHeight - menuBarHeight;
        
        float sceneX = workPos.x + leftPanelWidth;
        float sceneY = workPos.y + menuBarHeight; // ImGui Y starts from top
        float sceneW = workSize.x - leftPanelWidth - rightPanelWidth;
        float sceneH = mainAreaHeight;
        
        // OpenGL Viewport Y starts from bottom
        // Window Height = SCR_HEIGHT (but SCR_HEIGHT is updated in callback, let's use actual window size)
        int winW, winH;
        glfwGetFramebufferSize(window, &winW, &winH);
        
        // The scene area in OpenGL coords:
        // X = sceneX
        // Y = winH - (sceneY + sceneH)  (Bottom of the scene area)
        // W = sceneW
        // H = sceneH
        
        // Aspect Ratio Maintenance (1920x1080)
        float targetAspect = 1920.0f / 1080.0f;
        float currentAspect = sceneW / sceneH;
        
        float renderW, renderH;
        float renderX, renderY;
        
        if (currentAspect > targetAspect) {
            // Wider than target, fit height
            renderH = sceneH;
            renderW = renderH * targetAspect;
            renderX = sceneX + (sceneW - renderW) * 0.5f;
            renderY = winH - (sceneY + sceneH); // Bottom aligned
        } else {
            // Taller than target, fit width
            renderW = sceneW;
            renderH = renderW / targetAspect;
            renderX = sceneX;
            renderY = winH - (sceneY + sceneH) + (sceneH - renderH) * 0.5f; // Center vertically in the slot
        }

        // Render to Screen (Default Framebuffer)
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDisable(GL_SCISSOR_TEST); // Disable Scissor Test to ensure clear works on full window
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f); // Dark background for the UI gaps
        glViewport(0, 0, winW, winH);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); // Clear entire window first
        
        // Set Viewport to the calculated Scene Area
        glViewport((GLint)renderX, (GLint)renderY, (GLint)renderW, (GLint)renderH);
        
        // Render Quad (Tone Mapping)
        screenShader.use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, colorBuffers[0]);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, pingpongColorbuffers[!horizontal]);
        screenShader.setInt("bloom", g_Bloom);
        screenShader.setFloat("bloomIntensity", g_BloomIntensityParam);
        screenShader.setInt("useFXAA", g_FXAA);
        screenShader.setVec2("resolution", glm::vec2(renderW, renderH)); // Update resolution uniform
        screenShader.setFloat("exposure", g_Exposure);
        screenShader.setFloat("gamma", g_Gamma);
        MeshData::renderQuad();

        // ---------------------------------------------------------
        // UI Overlay Pass (Draw Icons for Lights)
        // We draw this AFTER tone mapping but BEFORE ImGui so it feels like part of the scene but unlit
        // Actually, easiest way is to use ImGui::GetForegroundDrawList()
        // We need to project world coordinates to screen coordinates
        
        // Restore Viewport for ImGui (Full Window)
        glViewport(0, 0, winW, winH);

        // Project Lights to Screen
        // We need 'projection' and 'view' matrices used for the scene
        // Re-calculate them as they were local variables in the render loop
        glm::mat4 overlayProjection = glm::perspective(glm::radians(camera.Zoom), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 100.0f);
        glm::mat4 overlayView = camera.GetViewMatrix();
        
        ImDrawList* drawList = ImGui::GetForegroundDrawList();
        
        for (const auto& obj : sceneObjects) {
            if (obj.type == POINT_LIGHT) {
                // Project 3D position to Clip Space
                glm::vec4 clipSpace = overlayProjection * overlayView * glm::vec4(obj.position, 1.0f);
                
                // Perspective Divide to NDC
                if (clipSpace.w > 0.0f) { // Only draw if in front of camera
                    glm::vec3 ndc = glm::vec3(clipSpace) / clipSpace.w;
                    
                    // Convert NDC to Screen Coordinates (relative to the Render Viewport)
                    // NDC [-1, 1] -> [0, 1]
                    float screenX_norm = (ndc.x + 1.0f) * 0.5f;
                    float screenY_norm = (1.0f - ndc.y) * 0.5f; // Flip Y for screen coords
                    
                    // Map to actual Render Viewport on screen
                    // Note: renderY is OpenGL bottom-left, ImGui needs Top-Left
                    // ImGui Screen Y = (winH - (renderY + renderH)) + screenY_norm * renderH
                    // Wait, renderY is bottom-left in OpenGL.
                    // ImGui (0,0) is Top-Left.
                    // OpenGL (0,0) is Bottom-Left.
                    // So OpenGL Y = renderY means ImGui Y = winH - renderY - renderH (Top of viewport)
                    
                    float viewportTopY = winH - (renderY + renderH);
                    float finalX = renderX + screenX_norm * renderW;
                    float finalY = viewportTopY + screenY_norm * renderH;
                    
                    // Draw Icon (Circle with "L" text or just a sun/bulb icon)
                    drawList->AddCircleFilled(ImVec2(finalX, finalY), 10.0f, IM_COL32(255, 255, 0, 200));
                    drawList->AddCircle(ImVec2(finalX, finalY), 10.0f, IM_COL32(255, 255, 255, 255));
                    
                    // Optional: Add text
                    // drawList->AddText(ImVec2(finalX + 12, finalY - 7), IM_COL32(255, 255, 255, 255), obj.name.c_str());
                    
                    // Interaction: Select on Click?
                    // Simple hit test
                    ImVec2 mousePos = ImGui::GetMousePos();
                    float dist = sqrt(pow(mousePos.x - finalX, 2) + pow(mousePos.y - finalY, 2));
                    if (dist < 15.0f && ImGui::IsMouseClicked(0)) {
                        // Find index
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

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // glfw: swap buffers and poll IO events (keys pressed/released, mouse moved etc.)
        // -------------------------------------------------------------------------------
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    // glfw: terminate, clearing all previously allocated GLFW resources.
    // ------------------------------------------------------------------
    glfwTerminate();
    return 0;
}

// process all input: query GLFW whether relevant keys are pressed/released this frame and react accordingly
// ---------------------------------------------------------------------------------------------------------
void processInput(GLFWwindow *window)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    // Camera Movement Logic: Only when Right Mouse Button is held
    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS)
    {
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            camera.ProcessKeyboard(FORWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            camera.ProcessKeyboard(BACKWARD, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            camera.ProcessKeyboard(LEFT, deltaTime);
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            camera.ProcessKeyboard(RIGHT, deltaTime);
    }
}

// glfw: whenever the window size changed (by OS or user resize) this callback function executes
// ---------------------------------------------------------------------------------------------
void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
    // make sure the viewport matches the new window dimensions; note that width and 
    // height will be significantly larger than specified on retina displays.
    glViewport(0, 0, width, height);
    if (width > 0 && height > 0) {
        ConfigureFramebuffers(width, height);

        // Clear and Swap to prevent ghosting during resize blocking
        glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glfwSwapBuffers(window);
    }
}

// glfw: whenever the mouse moves, this callback is called
// -------------------------------------------------------
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    // Only process camera rotation if Right Mouse Button is held down
    if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) != GLFW_PRESS)
    {
        firstMouse = true; // Reset so next click doesn't jump
        // Make sure cursor is visible and free when not rotating
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        return;
    }

    // If Right Click IS held, hide cursor and capture movement
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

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

    camera.ProcessMouseMovement(xoffset, yoffset);
}

// glfw: whenever the mouse scroll wheel scrolls, this callback is called
// ----------------------------------------------------------------------
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
    // Always allow zoom, or maybe only when hovering scene? 
    // For now, let's allow it always but maybe check if ImGui is capturing mouse?
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantCaptureMouse) return;

    camera.ProcessMouseScroll(static_cast<float>(yoffset));
}

unsigned int loadCubemap(std::vector<std::string> faces)
{
    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);

    int width, height, nrChannels;
    for (unsigned int i = 0; i < faces.size(); i++)
    {
        unsigned char *data = stbi_load(faces[i].c_str(), &width, &height, &nrChannels, 0);
        if (data)
        {
            GLenum format;
            if (nrChannels == 1)
                format = GL_RED;
            else if (nrChannels == 3)
                format = GL_RGB;
            else if (nrChannels == 4)
                format = GL_RGBA;

            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 
                         0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data
            );
            stbi_image_free(data);
        }
        else
        {
            std::cout << "Cubemap texture failed to load at path: " << faces[i] << std::endl;
            stbi_image_free(data);
        }
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    return textureID;
}

unsigned int loadTexture(char const * path)
{
    std::string pathStr = path;
    if (g_TextureCache.find(pathStr) != g_TextureCache.end()) {
        return g_TextureCache[pathStr];
    }

    unsigned int textureID;
    glGenTextures(1, &textureID);

    int width, height, nrComponents;
    unsigned char *data = stbi_load(path, &width, &height, &nrComponents, 0);
    if (data)
    {
        GLenum format;
        if (nrComponents == 1)
            format = GL_RED;
        else if (nrComponents == 3)
            format = GL_RGB;
        else if (nrComponents == 4)
            format = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(data);
        g_TextureCache[pathStr] = textureID;
    }
    else
    {
        std::cout << "Texture failed to load at path: " << path << std::endl;
        stbi_image_free(data);
        g_TextureCache[pathStr] = 0; // Cache failure to avoid reloading
        return 0; 
    }

    return textureID;
}
