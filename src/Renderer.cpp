#include "Renderer.h"
#include "Log.h"
#include "MaterialBinder.h"
#include "RenderStats.h"
#include "ResourceManager.h"
#include "IBLBaker.h"
#include "CSM.h"
#include "UniformBuffers.h"
#include "passes/ShadowPass.h"
#include "passes/ForwardPass.h"
#include "passes/SSAOPass.h"
#include "passes/SkyboxPass.h"
#include "passes/GridPass.h"
#include "passes/SSRPass.h"
#include "passes/TransparentPass.h"
#include "passes/BloomPass.h"
#include "passes/TonemapPass.h"
#include "passes/FXAAPass.h"
#include "passes/TAAPass.h"
#include "passes/DebugViewPass.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <string>
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

Renderer::Renderer() = default;

Renderer::~Renderer() {
    if (!initialized) return;
    glDeleteFramebuffers(1, &targets.sceneFBO);
    glDeleteTextures(2, targets.colorBuffers);
    if (targets.gNormal) glDeleteTextures(1, &targets.gNormal);
    if (targets.gDepth) glDeleteTextures(1, &targets.gDepth);
    if (targets.rbo) glDeleteRenderbuffers(1, &targets.rbo);
    glDeleteFramebuffers(2, targets.pingpongFBO);
    glDeleteTextures(2, targets.pingpongColor);
    glDeleteFramebuffers(1, &targets.shadowFBO);
    glDeleteTextures(1, &targets.shadowMap);
    if (targets.ssaoFBO) glDeleteFramebuffers(1, &targets.ssaoFBO);
    if (targets.ssaoColor) glDeleteTextures(1, &targets.ssaoColor);
    if (targets.ssaoBlurFBO) glDeleteFramebuffers(1, &targets.ssaoBlurFBO);
    if (targets.ssaoBlurColor) glDeleteTextures(1, &targets.ssaoBlurColor);
    if (targets.ssaoNoise) glDeleteTextures(1, &targets.ssaoNoise);
    if (targets.bloomMipFBO[0]) {
        glDeleteFramebuffers(FrameTargets::BloomMips, targets.bloomMipFBO);
        glDeleteTextures(FrameTargets::BloomMips, targets.bloomMipColor);
    }
    if (targets.skybox.valid())
        glDeleteTextures(1, &targets.skybox.id);
    if (targets.irradiance.valid())
        glDeleteTextures(1, &targets.irradiance.id);
    if (targets.prefilter.valid())
        glDeleteTextures(1, &targets.prefilter.id);
    if (targets.brdfLUT.valid())
        glDeleteTextures(1, &targets.brdfLUT.id);
    if (targets.ldrFBO) {
        glDeleteFramebuffers(1, &targets.ldrFBO);
        glDeleteTextures(1, &targets.ldrColor);
    }
    if (targets.historyFBO[0]) {
        glDeleteFramebuffers(2, targets.historyFBO);
        glDeleteTextures(2, targets.historyColor);
    }
    if (targets.viewportFBO) {
        glDeleteFramebuffers(1, &targets.viewportFBO);
        glDeleteTextures(1, &targets.viewportColor);
    }
}

void Renderer::Init(int w, int h) {
    pbrShader = std::make_unique<Shader>("shaders/pbr_vs.glsl", "shaders/pbr_fs.glsl");
    bpShader = std::make_unique<Shader>("shaders/blinn_phong_vs.glsl", "shaders/blinn_phong_fs.glsl");
    toonShader = std::make_unique<Shader>("shaders/toon_vs.glsl", "shaders/toon_fs.glsl");
    skyboxShader = std::make_unique<Shader>("shaders/skybox_vs.glsl", "shaders/skybox_fs.glsl");
    screenShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/screen_fs.glsl");
    fxaaShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/fxaa_fs.glsl");
    taaShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/taa_fs.glsl");
    blurShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/blur_fs.glsl");
    bloomDownShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/bloom_downsample_fs.glsl");
    bloomCombineShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/bloom_combine_fs.glsl");
    depthShader = std::make_unique<Shader>("shaders/shadow_depth_vs.glsl", "shaders/shadow_depth_fs.glsl");
    outlineShader = std::make_unique<Shader>("shaders/outline_vs.glsl", "shaders/outline_fs.glsl");
    ssaoShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/ssao_fs.glsl");
    ssaoBlurShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/ssao_blur_fs.glsl");
    ssaoApplyShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/ssao_apply_fs.glsl");
    ssrShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/ssr_fs.glsl");
    gridShader = std::make_unique<Shader>("shaders/grid_vs.glsl", "shaders/grid_fs.glsl");
    debugViewShader = std::make_unique<Shader>("shaders/screen_vs.glsl", "shaders/debug_view_fs.glsl");

    shaderSet.pbr = pbrShader.get();
    shaderSet.blinnPhong = bpShader.get();
    shaderSet.toon = toonShader.get();
    shaderSet.skybox = skyboxShader.get();
    shaderSet.screen = screenShader.get();
    shaderSet.fxaa = fxaaShader.get();
    shaderSet.taa = taaShader.get();
    shaderSet.blur = blurShader.get();
    shaderSet.bloomDown = bloomDownShader.get();
    shaderSet.bloomCombine = bloomCombineShader.get();
    shaderSet.shadowDepth = depthShader.get();
    shaderSet.outline = outlineShader.get();
    shaderSet.ssao = ssaoShader.get();
    shaderSet.ssaoBlur = ssaoBlurShader.get();
    shaderSet.ssaoApply = ssaoApplyShader.get();
    shaderSet.ssr = ssrShader.get();
    shaderSet.grid = gridShader.get();
    shaderSet.debugView = debugViewShader.get();

    MaterialBinder::BindSamplerUnits(*pbrShader, *bpShader, *toonShader);

    skyboxShader->use();
    skyboxShader->setInt("skybox", 0);
    screenShader->use();
    screenShader->setInt("screenTexture", 0);
    screenShader->setInt("bloomBlur", 1);
    fxaaShader->use();
    fxaaShader->setInt("inputTexture", 0);
    taaShader->use();
    taaShader->setInt("currentColor", 0);
    taaShader->setInt("historyColor", 1);
    taaShader->setInt("gDepth", 2);
    blurShader->use();
    blurShader->setInt("image", 0);
    bloomDownShader->use();
    bloomDownShader->setInt("src", 0);
    bloomCombineShader->use();
    for (int i = 0; i < FrameTargets::BloomMips; ++i)
        bloomCombineShader->setInt("mip" + std::to_string(i), i);

    hotReload.WatchShader(pbrShader.get(), "shaders/pbr_vs.glsl", "shaders/pbr_fs.glsl");
    hotReload.WatchShader(bpShader.get(), "shaders/blinn_phong_vs.glsl", "shaders/blinn_phong_fs.glsl");
    hotReload.WatchShader(toonShader.get(), "shaders/toon_vs.glsl", "shaders/toon_fs.glsl");
    hotReload.WatchShader(skyboxShader.get(), "shaders/skybox_vs.glsl", "shaders/skybox_fs.glsl");
    hotReload.WatchShader(screenShader.get(), "shaders/screen_vs.glsl", "shaders/screen_fs.glsl");
    hotReload.WatchShader(fxaaShader.get(), "shaders/screen_vs.glsl", "shaders/fxaa_fs.glsl");
    hotReload.WatchShader(taaShader.get(), "shaders/screen_vs.glsl", "shaders/taa_fs.glsl");
    hotReload.WatchShader(blurShader.get(), "shaders/screen_vs.glsl", "shaders/blur_fs.glsl");
    hotReload.WatchShader(bloomDownShader.get(), "shaders/screen_vs.glsl", "shaders/bloom_downsample_fs.glsl");
    hotReload.WatchShader(bloomCombineShader.get(), "shaders/screen_vs.glsl", "shaders/bloom_combine_fs.glsl");
    hotReload.WatchShader(depthShader.get(), "shaders/shadow_depth_vs.glsl", "shaders/shadow_depth_fs.glsl");
    hotReload.WatchShader(outlineShader.get(), "shaders/outline_vs.glsl", "shaders/outline_fs.glsl");
    hotReload.WatchShader(ssaoShader.get(), "shaders/screen_vs.glsl", "shaders/ssao_fs.glsl");
    hotReload.WatchShader(ssaoBlurShader.get(), "shaders/screen_vs.glsl", "shaders/ssao_blur_fs.glsl");
    hotReload.WatchShader(ssaoApplyShader.get(), "shaders/screen_vs.glsl", "shaders/ssao_apply_fs.glsl");
    hotReload.WatchShader(ssrShader.get(), "shaders/screen_vs.glsl", "shaders/ssr_fs.glsl");
    hotReload.WatchShader(gridShader.get(), "shaders/grid_vs.glsl", "shaders/grid_fs.glsl");
    hotReload.WatchShader(debugViewShader.get(), "shaders/screen_vs.glsl", "shaders/debug_view_fs.glsl");
    hotReload.WatchTextureDirectory("Resource/Texture");

    InitSsaoKernel();

    targets.skybox = ResourceManager::LoadCubemap({
        "Resource/Texture/Cubemap/px.png",
        "Resource/Texture/Cubemap/nx.png",
        "Resource/Texture/Cubemap/py.png",
        "Resource/Texture/Cubemap/ny.png",
        "Resource/Texture/Cubemap/pz.png",
        "Resource/Texture/Cubemap/nz.png"
    });

    // Bake true IBL from the environment cubemap (once at init)
    IBLBaker::BakeFromCubemap(targets.skybox.gl(), targets);
    // Restore default viewport after offscreen bake
    glViewport(0, 0, w, h);

    ConfigureShadowMap();
    ConfigureFramebuffers(w, h);
    ubos.Init();
    BindAllUboBlocks();

    passes.clear();
    passes.push_back(std::make_unique<ShadowPass>());
    passes.push_back(std::make_unique<ForwardPass>());
    passes.push_back(std::make_unique<SSAOPass>()); // after opaque, before skybox
    passes.push_back(std::make_unique<SkyboxPass>());
    passes.push_back(std::make_unique<GridPass>());  // ground reference, over the sky
    passes.push_back(std::make_unique<SSRPass>());   // after sky so reflections can catch it
    passes.push_back(std::make_unique<TransparentPass>());
    passes.push_back(std::make_unique<BloomPass>());
    passes.push_back(std::make_unique<TonemapPass>());
    passes.push_back(std::make_unique<TAAPass>());
    passes.push_back(std::make_unique<FXAAPass>());
    passes.push_back(std::make_unique<DebugViewPass>()); // optional override of the viewport

    passTimers.clear();
    passTimers.reserve(passes.size());
    for (size_t i = 0; i < passes.size(); ++i)
        passTimers.push_back(std::make_unique<GpuTimer>());

    initialized = true;
}

void Renderer::Resize(int w, int h) {
    if (w <= 0 || h <= 0) return;
    ConfigureFramebuffers(w, h);
}

void Renderer::ConfigureShadowMap() {
    if (targets.shadowFBO == 0) {
        glGenFramebuffers(1, &targets.shadowFBO);
        glGenTextures(1, &targets.shadowMap);
    }
    glBindTexture(GL_TEXTURE_2D_ARRAY, targets.shadowMap);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT32F,
                 FrameTargets::ShadowSize, FrameTargets::ShadowSize,
                 LightFrameData::MaxCascades,
                 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, targets.shadowFBO);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, targets.shadowMap, 0, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::InitSsaoKernel() {
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    std::default_random_engine gen(1337);

    for (int i = 0; i < FrameTargets::SsaoKernelSize; ++i) {
        glm::vec3 sample(
            dist(gen) * 2.0f - 1.0f,
            dist(gen) * 2.0f - 1.0f,
            dist(gen)); // hemisphere
        sample = glm::normalize(sample);
        sample *= dist(gen);
        float scale = (float)i / (float)FrameTargets::SsaoKernelSize;
        scale = 0.1f + scale * scale * 0.9f; // closer samples denser
        targets.ssaoKernel[i] = sample * scale;
    }

    std::vector<glm::vec3> noise;
    noise.reserve(16);
    for (int i = 0; i < 16; ++i) {
        noise.emplace_back(dist(gen) * 2.0f - 1.0f, dist(gen) * 2.0f - 1.0f, 0.0f);
    }
    if (targets.ssaoNoise == 0)
        glGenTextures(1, &targets.ssaoNoise);
    glBindTexture(GL_TEXTURE_2D, targets.ssaoNoise);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, 4, 4, 0, GL_RGB, GL_FLOAT, noise.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
}

void Renderer::ConfigureFramebuffers(int w, int h) {
    targets.width = static_cast<unsigned int>(w);
    targets.height = static_cast<unsigned int>(h);

    if (targets.sceneFBO == 0) {
        glGenFramebuffers(1, &targets.sceneFBO);
        glGenTextures(2, targets.colorBuffers);
        glGenTextures(1, &targets.gNormal);
        glGenTextures(1, &targets.gDepth);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, targets.sceneFBO);
    for (unsigned int i = 0; i < 2; i++) {
        glBindTexture(GL_TEXTURE_2D, targets.colorBuffers[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, w, h, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, targets.colorBuffers[i], 0);
    }

    glBindTexture(GL_TEXTURE_2D, targets.gNormal);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, targets.gNormal, 0);

    glBindTexture(GL_TEXTURE_2D, targets.gDepth);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH24_STENCIL8, w, h, 0,
                 GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, targets.gDepth, 0);

    unsigned int attachments[3] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };
    glDrawBuffers(3, attachments);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Log::Error("Framebuffer not complete!");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    targets.ssaoWidth = std::max(1u, (unsigned int)w / 2);
    targets.ssaoHeight = std::max(1u, (unsigned int)h / 2);
    if (targets.ssaoFBO == 0) {
        glGenFramebuffers(1, &targets.ssaoFBO);
        glGenTextures(1, &targets.ssaoColor);
        glGenFramebuffers(1, &targets.ssaoBlurFBO);
        glGenTextures(1, &targets.ssaoBlurColor);
    }
    glBindTexture(GL_TEXTURE_2D, targets.ssaoColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, targets.ssaoWidth, targets.ssaoHeight, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, targets.ssaoFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, targets.ssaoColor, 0);

    glBindTexture(GL_TEXTURE_2D, targets.ssaoBlurColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R16F, targets.ssaoWidth, targets.ssaoHeight, 0, GL_RED, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, targets.ssaoBlurFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, targets.ssaoBlurColor, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    if (targets.pingpongFBO[0] == 0) {
        glGenFramebuffers(2, targets.pingpongFBO);
        glGenTextures(2, targets.pingpongColor);
    }
    for (unsigned int i = 0; i < 2; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, targets.pingpongFBO[i]);
        glBindTexture(GL_TEXTURE_2D, targets.pingpongColor[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, w, h, 0, GL_RGB, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, targets.pingpongColor[i], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            Log::Error("PingPong Framebuffer not complete!");
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    if (targets.bloomMipFBO[0] == 0) {
        glGenFramebuffers(FrameTargets::BloomMips, targets.bloomMipFBO);
        glGenTextures(FrameTargets::BloomMips, targets.bloomMipColor);
    }
    int mw = w, mh = h;
    for (int i = 0; i < FrameTargets::BloomMips; ++i) {
        mw = std::max(1, mw / 2);
        mh = std::max(1, mh / 2);
        glBindTexture(GL_TEXTURE_2D, targets.bloomMipColor[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, mw, mh, 0, GL_RGB, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, targets.bloomMipFBO[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, targets.bloomMipColor[i], 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // LDR buffer for FXAA / TAA input
    if (targets.ldrFBO == 0) {
        glGenFramebuffers(1, &targets.ldrFBO);
        glGenTextures(1, &targets.ldrColor);
    }
    glBindTexture(GL_TEXTURE_2D, targets.ldrColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, targets.ldrFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, targets.ldrColor, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Log::Error("LDR Framebuffer not complete!");

    // TAA history ping-pong
    if (targets.historyFBO[0] == 0) {
        glGenFramebuffers(2, targets.historyFBO);
        glGenTextures(2, targets.historyColor);
    }
    for (int i = 0; i < 2; ++i) {
        glBindTexture(GL_TEXTURE_2D, targets.historyColor[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, w, h, 0, GL_RGB, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindFramebuffer(GL_FRAMEBUFFER, targets.historyFBO[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, targets.historyColor[i], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            Log::Error("TAA history FBO not complete!");
    }
    targets.historyIndex = 0;
    ResetTaaHistory();

    // Final viewport texture (ImGui Image source)
    if (targets.viewportFBO == 0) {
        glGenFramebuffers(1, &targets.viewportFBO);
        glGenTextures(1, &targets.viewportColor);
    }
    glBindTexture(GL_TEXTURE_2D, targets.viewportColor);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, w, h, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glBindFramebuffer(GL_FRAMEBUFFER, targets.viewportFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, targets.viewportColor, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        Log::Error("Viewport Framebuffer not complete!");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Renderer::BindAllUboBlocks() {
    Shader* list[] = {
        pbrShader.get(), bpShader.get(), toonShader.get(), outlineShader.get(),
        depthShader.get(), skyboxShader.get()
    };
    for (Shader* s : list) {
        if (s && s->ID)
            UBO::Manager::BindShaderBlocks(s->ID);
    }
}

void Renderer::ResetTaaHistory() {
    temporal.historyValid = false;
    temporal.warmFrames = 0;
    temporal.jitterNDC = glm::vec2(0.0f);
}

void Renderer::UpdateTemporal(Scene& scene, Camera& camera) {
    const float aspect = targets.height > 0
        ? float(targets.width) / float(targets.height) : 1.0f;

    temporal.prevViewProjJittered = temporal.viewProjJittered;
    temporal.view = camera.GetViewMatrix();
    temporal.projUnjittered = glm::perspective(glm::radians(camera.Zoom), aspect, 0.1f, 100.0f);
    temporal.projJittered = temporal.projUnjittered;
    temporal.jitterNDC = glm::vec2(0.0f);

    const bool taaOn = scene.globals.taa;
    if (taaOn != taaWasEnabled) {
        ResetTaaHistory();
        taaWasEnabled = taaOn;
    }

    // Seed one unjittered frame into history first — jittering with no history
    // is what causes the violent startup shimmer.
    const bool canJitter = taaOn && temporal.historyValid
        && targets.width > 0 && targets.height > 0;
    if (canJitter) {
        auto halton = [](int index, int base) {
            float f = 1.0f, r = 0.0f;
            int i = index;
            while (i > 0) {
                f /= float(base);
                r += f * float(i % base);
                i /= base;
            }
            return r;
        };
        // ~±0.35 px Halton (slightly under half-pixel — less startup/edge crawl)
        const int idx = (taaFrameIndex % 8) + 1;
        const float jx = (halton(idx, 2) - 0.5f) * 0.7f;
        const float jy = (halton(idx, 3) - 0.5f) * 0.7f;
        temporal.jitterNDC = glm::vec2(
            (jx * 2.0f) / float(targets.width),
            (jy * 2.0f) / float(targets.height));
        temporal.projJittered[2][0] += temporal.jitterNDC.x;
        temporal.projJittered[2][1] += temporal.jitterNDC.y;
        ++taaFrameIndex;
    }

    temporal.viewProjUnjittered = temporal.projUnjittered * temporal.view;
    temporal.viewProjJittered = temporal.projJittered * temporal.view;
}

void Renderer::UploadFrameUbos(Scene& scene, Camera& camera) {
    UBO::FrameData frame{};
    frame.view = temporal.view;
    frame.projection = temporal.projJittered;
    frame.camPos = glm::vec4(camera.Position, 1.0f);
    frame.ambientIntensity = scene.globals.ambientIntensity;
    frame.bloomThreshold = scene.globals.bloomThreshold;
    ubos.UploadFrame(frame);
    ubos.UploadLights(UBO::PackLights(lightData));
    ubos.UploadShadows(UBO::PackShadows(lightData));
    ubos.BindForDraw();
}

void Renderer::RebindSamplersAfterReload() {
    if (!pbrShader || !bpShader || !toonShader) return;
    BindAllUboBlocks();
    MaterialBinder::BindSamplerUnits(*pbrShader, *bpShader, *toonShader);
    skyboxShader->use();
    skyboxShader->setInt("skybox", 0);
    screenShader->use();
    screenShader->setInt("screenTexture", 0);
    screenShader->setInt("bloomBlur", 1);
    if (fxaaShader) {
        fxaaShader->use();
        fxaaShader->setInt("inputTexture", 0);
    }
    if (taaShader) {
        taaShader->use();
        taaShader->setInt("currentColor", 0);
        taaShader->setInt("historyColor", 1);
        taaShader->setInt("gDepth", 2);
    }
    blurShader->use();
    blurShader->setInt("image", 0);
    if (bloomDownShader) {
        bloomDownShader->use();
        bloomDownShader->setInt("src", 0);
    }
    if (bloomCombineShader) {
        bloomCombineShader->use();
        for (int i = 0; i < FrameTargets::BloomMips; ++i)
            bloomCombineShader->setInt("mip" + std::to_string(i), i);
    }
}

bool Renderer::UpdateHotReload(float dt) {
    bool changed = hotReload.Update(dt);
    if (changed)
        RebindSamplersAfterReload();
    return changed;
}

void Renderer::GatherLights(Scene& scene, Camera& camera, LightFrameData& out) {
    out = LightFrameData{};
    for (Entity e : scene.entities) {
        if (!scene.HasLight(e)) continue;
        const auto& L = scene.lights.at(e);
        const Transform& t = scene.Xform(e);

        if ((L.type == LightType::Point || L.type == LightType::Spot) &&
            out.localCount < LightFrameData::MaxLocalLights) {
            int i = out.localCount++;
            out.positions[i] = scene.WorldPosition(e);
            out.colors[i] = L.color * L.intensity;
            out.directions[i] = glm::length(L.direction) > 0.0001f
                ? glm::normalize(L.direction)
                : glm::vec3(0.0f, -1.0f, 0.0f);
            out.types[i] = (L.type == LightType::Spot) ? 1 : 0;
            out.ranges[i] = std::max(L.range, 0.1f);
            float inner = glm::radians(std::min(L.spotInnerDeg, L.spotOuterDeg));
            float outer = glm::radians(std::max(L.spotInnerDeg, L.spotOuterDeg));
            out.innerCutoffs[i] = std::cos(inner);
            out.outerCutoffs[i] = std::cos(outer);
        } else if (L.type == LightType::Directional && !out.hasDirectional) {
            out.hasDirectional = true;
            out.dirDirection = glm::length(L.direction) > 0.0001f
                ? glm::normalize(L.direction)
                : glm::vec3(-0.2f, -1.0f, -0.3f);
            out.dirColor = L.color * L.intensity;
        }
    }

    if (!out.hasDirectional) {
        out.dirDirection = glm::vec3(-0.2f, -1.0f, -0.3f);
        out.dirColor = glm::vec3(0.0f);
    }

    float aspect = (targets.height > 0)
        ? float(targets.width) / float(targets.height)
        : 1.0f;
    CSM::ComputeCascades(camera, aspect, out.dirDirection, scene.globals, out);
}

void Renderer::RenderFrame(Scene& scene, Camera& camera) {
    if (targets.width == 0 || targets.height == 0) return;

    RenderStats::Reset();

    UpdateTemporal(scene, camera);
    GatherLights(scene, camera, lightData);
    UploadFrameUbos(scene, camera);

    RenderContext ctx;
    ctx.scene = &scene;
    ctx.camera = &camera;
    ctx.targets = &targets;
    ctx.lights = &lightData;
    ctx.shaders = &shaderSet;
    ctx.ubos = &ubos;
    ctx.temporal = &temporal;

    std::vector<RenderStats::PassTiming> timings;
    for (size_t i = 0; i < passes.size(); ++i) {
        const bool timed = i < passTimers.size() && passTimers[i]->Begin();
        passes[i]->Execute(ctx);
        if (timed) {
            passTimers[i]->End();
            if (passTimers[i]->HasResult())
                timings.push_back({ passes[i]->Name(), passTimers[i]->Milliseconds() });
        }
    }

    std::sort(timings.begin(), timings.end(),
              [](const RenderStats::PassTiming& a, const RenderStats::PassTiming& b) {
                  return a.ms > b.ms;
              });
    RenderStats::SetPassTimings(std::move(timings));

    // One-shot startup summary so bottlenecks are visible in the console too.
    static int frameCounter = 0;
    if (++frameCounter == 240) {
        std::string summary = "GPU timings (ms):";
        for (const auto& t : RenderStats::passTimings) {
            summary += " " + t.name + "=" + std::to_string(t.ms).substr(0, 4);
        }
        Log::Info(summary);
    }

    // After a successful TAA resolve, history becomes valid for the next frame
    if (scene.globals.taa) {
        temporal.historyValid = true;
        temporal.warmFrames = std::min(temporal.warmFrames + 1, 64);
    }
}

