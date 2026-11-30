#ifndef TRANSPARENT_PASS_H
#define TRANSPARENT_PASS_H

#include "IPass.h"

// Alpha-blended meshes, sorted back-to-front. Runs after Skybox.
class TransparentPass : public IPass {
public:
    const char* Name() const override { return "Transparent"; }
    void Execute(RenderContext& ctx) override;
};

#endif
