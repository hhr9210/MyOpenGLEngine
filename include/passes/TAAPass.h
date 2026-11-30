#ifndef TAA_PASS_H
#define TAA_PASS_H

#include "IPass.h"

class TAAPass : public IPass {
public:
    const char* Name() const override { return "TAA"; }
    void Execute(RenderContext& ctx) override;
};

#endif
