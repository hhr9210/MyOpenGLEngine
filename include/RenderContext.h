#ifndef RENDER_CONTEXT_H
#define RENDER_CONTEXT_H

#include "Shader.h"
#include "Scene.h"
#include "Camera.h"
#include "ResourceHandle.h"
#include "BoundsUtil.h"

#include <glm/glm.hpp>

namespace UBO { class Manager; }

struct ViewportRect {
    float x = 0, y = 0, w = 0, h = 0;
};

struct FrameTargets {
    static constexpr unsigned int ShadowSize = 2048;
    static constexpr int SsaoKernelSize = 64;

    unsigned int sceneFBO = 0;
    unsigned int colorBuffers[2] = {0, 0}; // 0 HDR color, 1 bloom extract
    unsigned int gNormal = 0;              // view-space normals + roughness in A (RGBA16F)
    unsigned int gDepth = 0;               // depth-stencil texture (sampleable)
    unsigned int rbo = 0;                  // unused if gDepth is set (kept for compat)

    unsigned int pingpongFBO[2] = {0, 0};
    unsigned int pingpongColor[2] = {0, 0};

    unsigned int shadowFBO = 0;
    unsigned int shadowMap = 0; // GL_TEXTURE_2D_ARRAY depth (cascades)

    unsigned int viewportFBO = 0;
    unsigned int viewportColor = 0;

    // LDR intermediate for FXAA / TAA (tonemap → ldr → AA → viewport)
    unsigned int ldrFBO = 0;
    unsigned int ldrColor = 0;

    // TAA history ping-pong (LDR)
    unsigned int historyFBO[2]{};
    unsigned int historyColor[2]{};
    int historyIndex = 0; // next write index

    // SSAO (half-resolution)
    unsigned int ssaoFBO = 0;
    unsigned int ssaoColor = 0;
    unsigned int ssaoBlurFBO = 0;
    unsigned int ssaoBlurColor = 0;
    unsigned int ssaoNoise = 0;
    unsigned int ssaoWidth = 0;
    unsigned int ssaoHeight = 0;
    glm::vec3 ssaoKernel[SsaoKernelSize]{};

    // Bloom mip pyramid (bright extract → downsample → weighted combine)
    static constexpr int BloomMips = 5;
    unsigned int bloomMipFBO[BloomMips]{};
    unsigned int bloomMipColor[BloomMips]{};

    CubemapHandle skybox;
    CubemapHandle irradiance;
    CubemapHandle prefilter;
    TextureHandle brdfLUT;

    unsigned int width = 0;
    unsigned int height = 0;
    bool bloomHorizontal = true;
};

struct LightFrameData {
    static constexpr int MaxLocalLights = 8;
    static constexpr int MaxCascades = 4;

    int localCount = 0;
    glm::vec3 positions[MaxLocalLights]{};
    glm::vec3 colors[MaxLocalLights]{};
    glm::vec3 directions[MaxLocalLights]{};
    int types[MaxLocalLights]{};
    float ranges[MaxLocalLights]{};
    float innerCutoffs[MaxLocalLights]{};
    float outerCutoffs[MaxLocalLights]{};

    glm::vec3 dirDirection{-0.2f, -1.0f, -0.3f};
    glm::vec3 dirColor{0.0f};
    bool hasDirectional = false;

    // CSM
    int cascadeCount = 4;
    glm::mat4 cascadeMatrices[MaxCascades]{};
    float cascadeSplits[MaxCascades]{}; // positive view-space distances
    AABB cascadeBounds[MaxCascades]{};  // world AABB for caster culling
    float shadowBias = 0.002f;
    bool showCascades = false;
    // Legacy alias: cascade 0 matrix (some passes may still set lightSpaceMatrix)
    glm::mat4 lightSpaceMatrix{1.0f};
};

struct ShaderSet {
    Shader* pbr = nullptr;
    Shader* blinnPhong = nullptr;
    Shader* toon = nullptr;
    Shader* skybox = nullptr;
    Shader* screen = nullptr;
    Shader* fxaa = nullptr;
    Shader* taa = nullptr;
    Shader* blur = nullptr;
    Shader* bloomDown = nullptr;
    Shader* bloomCombine = nullptr;
    Shader* shadowDepth = nullptr;
    Shader* outline = nullptr;
    Shader* ssao = nullptr;
    Shader* ssaoBlur = nullptr;
    Shader* ssaoApply = nullptr;
    Shader* ssr = nullptr;
    Shader* grid = nullptr;
    Shader* debugView = nullptr;
};

// Per-frame camera matrices (shared by UBO, cull, SSAO, skybox, TAA)
struct TemporalFrame {
    glm::mat4 view{1.0f};
    glm::mat4 projUnjittered{1.0f};
    glm::mat4 projJittered{1.0f};
    glm::mat4 viewProjUnjittered{1.0f};
    glm::mat4 viewProjJittered{1.0f};
    glm::mat4 prevViewProjJittered{1.0f};
    glm::vec2 jitterNDC{0.0f};
    bool historyValid = false;
    int warmFrames = 0; // frames since history reset (ramps blend)
};

struct RenderContext {
    Scene* scene = nullptr;
    Camera* camera = nullptr;
    FrameTargets* targets = nullptr;
    LightFrameData* lights = nullptr;
    ShaderSet* shaders = nullptr;
    UBO::Manager* ubos = nullptr;
    TemporalFrame* temporal = nullptr;
};

#endif
