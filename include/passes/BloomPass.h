#ifndef BLOOM_PASS_H
#define BLOOM_PASS_H

#include "IPass.h"

class BloomPass : public IPass {
public:
    const char* Name() const override { return "Bloom"; }
    void Execute(RenderContext& ctx) override;
};

#endif
