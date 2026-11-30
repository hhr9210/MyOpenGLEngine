#ifndef FXAA_PASS_H
#define FXAA_PASS_H

#include "IPass.h"

class FXAAPass : public IPass {
public:
    const char* Name() const override { return "FXAA"; }
    void Execute(RenderContext& ctx) override;
};

#endif
