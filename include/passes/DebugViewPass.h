#ifndef DEBUG_VIEW_PASS_H
#define DEBUG_VIEW_PASS_H

#include "IPass.h"

// Optional full-screen diagnostic view: normals / depth / SSAO / HDR colour.
class DebugViewPass : public IPass {
public:
    const char* Name() const override { return "DebugView"; }
    void Execute(RenderContext& ctx) override;
};

#endif
