#ifndef FORWARD_PASS_H
#define FORWARD_PASS_H

#include "IPass.h"

class ForwardPass : public IPass {
public:
    const char* Name() const override { return "Forward"; }
    void Execute(RenderContext& ctx) override;
};

#endif
