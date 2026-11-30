#ifndef SKYBOX_PASS_H
#define SKYBOX_PASS_H

#include "IPass.h"

class SkyboxPass : public IPass {
public:
    const char* Name() const override { return "Skybox"; }
    void Execute(RenderContext& ctx) override;
};

#endif
