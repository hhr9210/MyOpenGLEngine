#ifndef TONEMAP_PASS_H
#define TONEMAP_PASS_H

#include "IPass.h"

class TonemapPass : public IPass {
public:
    const char* Name() const override { return "Tonemap"; }
    void Execute(RenderContext& ctx) override;
};

#endif
