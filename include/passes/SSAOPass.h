#ifndef SSAO_PASS_H
#define SSAO_PASS_H

#include "IPass.h"

class SSAOPass : public IPass {
public:
    const char* Name() const override { return "SSAO"; }
    void Execute(RenderContext& ctx) override;
};

#endif
