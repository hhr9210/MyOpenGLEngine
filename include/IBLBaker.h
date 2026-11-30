#ifndef IBL_BAKER_H
#define IBL_BAKER_H

#include "RenderContext.h"

// One-shot bake: env cubemap → irradiance + prefiltered specular + BRDF LUT
class IBLBaker {
public:
    static constexpr unsigned IrradianceSize = 32;
    static constexpr unsigned PrefilterSize = 128;
    static constexpr unsigned PrefilterMipLevels = 5;
    static constexpr unsigned BrdfSize = 512;

    // Fills targets.irradiance / prefilter / brdfLUT from an existing env cubemap (e.g. skybox)
    static void BakeFromCubemap(unsigned int envCubemap, FrameTargets& targets);
};

#endif
