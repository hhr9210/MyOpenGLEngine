#ifndef IPASS_H
#define IPASS_H

#include "RenderContext.h"

class IPass {
public:
    virtual ~IPass() = default;
    virtual const char* Name() const = 0;
    virtual void Execute(RenderContext& ctx) = 0;
};

#endif
