#ifndef SSR_PASS_H
#define SSR_PASS_H

#include "IPass.h"

class SSRPass : public IPass {
public:
    const char* Name() const override { return "SSR"; }
    void Execute(RenderContext& ctx) override;
};

#endif
