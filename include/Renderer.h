#ifndef RENDERER_H
#define RENDERER_H

#include "RenderContext.h"
#include "UniformBuffers.h"
#include "IPass.h"
#include "Shader.h"
#include "HotReload.h"
#include "GpuTimer.h"

#include <memory>
#include <vector>
#include <string>

class Renderer {
public:
    Renderer();
    ~Renderer();

    void Init(int width, int height);
    void Resize(int width, int height);

    void RenderFrame(Scene& scene, Camera& camera);
    // Poll shader/texture files; call once per frame
    bool UpdateHotReload(float dt);

    unsigned int Width() const { return targets.width; }
    unsigned int Height() const { return targets.height; }
    unsigned int ViewportTexture() const { return targets.viewportColor; }
    const std::string& HotReloadMessage() const { return hotReload.LastMessage(); }

    FrameTargets& Targets() { return targets; }
    const std::vector<std::unique_ptr<IPass>>& Passes() const { return passes; }

private:
    void ConfigureShadowMap();
    void ConfigureFramebuffers(int w, int h);
    void GatherLights(Scene& scene, Camera& camera, LightFrameData& out);
    void RebindSamplersAfterReload();
    void BindAllUboBlocks();
    void UploadFrameUbos(Scene& scene, Camera& camera);
    void UpdateTemporal(Scene& scene, Camera& camera);

    FrameTargets targets;
    LightFrameData lightData;
    ShaderSet shaderSet;
    HotReload hotReload;
    UBO::Manager ubos;
    TemporalFrame temporal;
    int taaFrameIndex = 0;
    bool taaWasEnabled = false;

    void ResetTaaHistory();

    std::unique_ptr<Shader> pbrShader;
    std::unique_ptr<Shader> bpShader;
    std::unique_ptr<Shader> toonShader;
    std::unique_ptr<Shader> skyboxShader;
    std::unique_ptr<Shader> screenShader;
    std::unique_ptr<Shader> fxaaShader;
    std::unique_ptr<Shader> taaShader;
    std::unique_ptr<Shader> blurShader;
    std::unique_ptr<Shader> bloomDownShader;
    std::unique_ptr<Shader> bloomCombineShader;
    std::unique_ptr<Shader> depthShader;
    std::unique_ptr<Shader> outlineShader;
    std::unique_ptr<Shader> ssaoShader;
    std::unique_ptr<Shader> ssaoBlurShader;
    std::unique_ptr<Shader> ssaoApplyShader;
    std::unique_ptr<Shader> ssrShader;
    std::unique_ptr<Shader> gridShader;
    std::unique_ptr<Shader> debugViewShader;

    std::vector<std::unique_ptr<IPass>> passes;
    std::vector<std::unique_ptr<GpuTimer>> passTimers;
    bool initialized = false;

    void InitSsaoKernel();
};

#endif
