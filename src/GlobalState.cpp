#include "../include/GlobalState.h"
#include "../include/MainRenderer.h"
#include <glad/glad.h>
#include <iostream>
//用于调整全局左侧面板参数

float g_Exposure = 1.0f;
float g_Gamma = 2.2f;
bool g_Bloom = true;
float g_AmbientIntensity = 0.082f;
float g_BloomThresholdParam = 0.1f;
float g_BloomIntensityParam = 0.05f;
int g_BloomBlurIterations = 3;
bool g_CursorEnabled = true;

bool g_UseVolumetricFog = false;
glm::vec3 g_VolFogColor = glm::vec3(0.6f, 0.7f, 0.8f);
float g_VolFogDensity = 0.04f;
float g_VolFogStartDistance = 0.0f;
float g_VolFogMaxDistance = 50.0f;
float g_VolFogHeight = 0.0f;
float g_VolFogHeightFalloff = 0.15f;
float g_VolFogIntensity = 1.0f;
int g_VolFogSteps = 24;
float g_VolFogNoiseScale = 0.18f;
float g_VolFogNoiseStrength = 1.1f;
float g_VolFogNoiseSpeed = 0.25f;
glm::vec3 g_VolFogWindDir = glm::vec3(1.0f, 0.0f, 0.2f);

bool g_GizmoEnabled = true;
GizmoMode g_GizmoMode = GIZMO_TRANSLATE;

// Anti-Aliasing
AntiAliasingMode g_AAMode = AA_FXAA;
int g_MSAASamples = 4;

// SSAO Defaults
bool g_UseSSAO = true;
int g_SSAOKernelSize = 64;
float g_SSAORadius = 0.5f;
float g_SSAOBias = 0.025f;
float g_SSAOPower = 1.0f;

// SSAO Instance - Deprecated in favor of MainRenderer's SSAO, but keeping simple struct usage if needed for UI?
// No, UI should update globals, MainRenderer reads globals. MainRenderer owns the SSAO renderer.
// So we don't need a global SSAO instance here for rendering logic.
// However, if GlobalState.h declared `extern SSAO ssao;` I should have removed it.
// I removed it from GlobalState.h in the previous step. So I must remove it here too.

bool g_UseSSR = false;
float g_SSRIntensity = 0.5f;
int g_SSRMaxSteps = 64;
float g_SSRStepSize = 0.25f;
float g_SSRMaxDistance = 100.0f;
float g_SSRThickness = 0.5f;
float g_SSRFresnelPower = 3.0f;
float g_SSREdgeFade = 0.15f;
float g_SSRRayBias = 0.1f;

ShadowMode g_ShadowMode = SHADOW_PCF;
int g_PCSSSampleCount = 16;
float g_PCSSSearchRadius = 12.0f;
float g_PCSSLightSize = 24.0f;

std::vector<SceneObject> sceneObjects;
int selectedObjectIdx = -1;
std::string g_CurrentScenePath = "";
std::map<std::string, unsigned int> g_TextureCache;

unsigned int SCR_WIDTH = 1600;
unsigned int SCR_HEIGHT = 900;

Camera camera(glm::vec3(0.0f, 1.0f, 5.0f));
float deltaTime = 0.0f;
float lastFrame = 0.0f;

// Global MainRenderer Instance
MainRenderer mainRenderer;
