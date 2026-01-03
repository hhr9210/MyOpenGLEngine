#ifndef GLOBALSTATE_H
#define GLOBALSTATE_H

#include <vector>
#include <map>
#include <string>
#include <glm/glm.hpp>
#include "SceneObject.h"
#include "Camera.h"
#include "SSAO.h" // Needed for SSAO struct definition if used elsewhere, or MainRenderer uses it.

class MainRenderer; // Forward declaration

extern float g_Exposure;
extern float g_Gamma;
extern bool g_Bloom;
extern float g_AmbientIntensity;
extern float g_BloomThresholdParam;
extern float g_BloomIntensityParam;
extern int g_BloomBlurIterations;
extern bool g_CursorEnabled;

extern bool g_UseVolumetricFog;
extern glm::vec3 g_VolFogColor;
extern float g_VolFogDensity;
extern float g_VolFogStartDistance;
extern float g_VolFogMaxDistance;
extern float g_VolFogHeight;
extern float g_VolFogHeightFalloff;
extern float g_VolFogIntensity;
extern int g_VolFogSteps;
extern float g_VolFogNoiseScale;
extern float g_VolFogNoiseStrength;
extern float g_VolFogNoiseSpeed;
extern glm::vec3 g_VolFogWindDir;

// Gizmo
enum GizmoMode {
    GIZMO_TRANSLATE = 0,
    GIZMO_ROTATE = 1,
    GIZMO_SCALE = 2
};
extern bool g_GizmoEnabled;
extern GizmoMode g_GizmoMode;

// Anti-Aliasing
enum AntiAliasingMode {
    AA_NONE = 0,
    AA_MSAA = 1,
    AA_FXAA = 2
};
extern AntiAliasingMode g_AAMode;
extern int g_MSAASamples;

// SSAO Global Parameters (Still used for UI control, passed to MainRenderer)
extern bool g_UseSSAO;
extern int g_SSAOKernelSize;
extern float g_SSAORadius;
extern float g_SSAOBias;
extern float g_SSAOPower;

// SSR
extern bool g_UseSSR;
extern float g_SSRIntensity;
extern int g_SSRMaxSteps;
extern float g_SSRStepSize;
extern float g_SSRMaxDistance;
extern float g_SSRThickness;
extern float g_SSRFresnelPower;
extern float g_SSREdgeFade;
extern float g_SSRRayBias;

// Shadows
enum ShadowMode {
    SHADOW_PCF = 0,
    SHADOW_PCSS = 1
};
extern ShadowMode g_ShadowMode;
extern int g_PCSSSampleCount;
extern float g_PCSSSearchRadius;
extern float g_PCSSLightSize;

extern std::vector<SceneObject> sceneObjects;
extern int selectedObjectIdx;
extern std::string g_CurrentScenePath;
extern std::map<std::string, unsigned int> g_TextureCache;

extern unsigned int SCR_WIDTH;
extern unsigned int SCR_HEIGHT;

extern Camera camera;
extern float deltaTime;
extern float lastFrame;

// Global MainRenderer Instance
extern MainRenderer mainRenderer;

#endif
