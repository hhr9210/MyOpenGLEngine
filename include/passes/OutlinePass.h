#ifndef OUTLINE_PASS_H
#define OUTLINE_PASS_H

#include "IPass.h"

class OutlinePass : public IPass {
public:
    const char* Name() const override { return "Outline"; }
    void Execute(RenderContext& ctx) override;
};

#endif
