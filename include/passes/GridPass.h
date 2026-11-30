#ifndef GRID_PASS_H
#define GRID_PASS_H

#include "IPass.h"

// Ground grid with world X/Z axes. Single quad + procedural lines in the
// fragment shader, so there is no line geometry to manage.
class GridPass : public IPass {
public:
    const char* Name() const override { return "Grid"; }
    void Execute(RenderContext& ctx) override;

private:
    void EnsureMesh();
    unsigned int vao = 0;
    unsigned int vbo = 0;
};

#endif
