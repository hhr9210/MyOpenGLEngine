#ifndef SHADOW_PASS_H
#define SHADOW_PASS_H

#include "IPass.h"

class ShadowPass : public IPass {
public:
    const char* Name() const override { return "Shadow"; }
    void Execute(RenderContext& ctx) override;

    // Bind cascade matrices / splits / array shadow map on a lighting shader
    static void UploadUniforms(Shader& s, const LightFrameData& lights, const FrameTargets& targets);
};

#endif
