#ifndef UNIFORM_BUFFERS_H
#define UNIFORM_BUFFERS_H

#include "RenderContext.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <cstddef>

namespace UBO {

enum Binding : GLuint {
    Frame = 0,
    Lights = 1,
    Shadow = 2
};

// std140 — keep layout identical to shaders/ubo_blocks.glsl
struct FrameData {
    glm::mat4 view{1.0f};
    glm::mat4 projection{1.0f};
    glm::vec4 camPos{0.0f};
    float ambientIntensity = 0.1f;
    float bloomThreshold = 1.0f;
    float _pad0 = 0.0f;
    float _pad1 = 0.0f;
};
static_assert(sizeof(FrameData) == 160, "FrameData std140 size");
static_assert(offsetof(FrameData, camPos) == 128, "FrameData.camPos offset");

struct LightsData {
    glm::vec4 lightPositionRange[8]{}; // xyz pos, w range
    glm::vec4 lightColorType[8]{};     // xyz color, w type (0/1)
    glm::vec4 lightDirectionPad[8]{};  // xyz direction
    glm::vec4 lightSpotData[8]{};      // x inner, y outer cos
    glm::vec4 dirDirection{0.0f};      // xyz dir, w hasDirectional
    glm::vec4 dirColor{0.0f};
    int localCount = 0;
    int _pad0 = 0;
    int _pad1 = 0;
    int _pad2 = 0;
};
static_assert(sizeof(LightsData) == 16 * 8 * 4 + 16 + 16 + 16, "LightsData std140 size");
static_assert(offsetof(LightsData, dirDirection) == 512, "LightsData.dirDirection offset");
static_assert(offsetof(LightsData, localCount) == 544, "LightsData.localCount offset");

struct ShadowData {
    glm::mat4 lightSpaceMatrices[4]{};
    glm::vec4 cascadePlaneDistances{0.0f}; // 4 splits packed
    int cascadeCount = 4;
    float shadowBias = 0.002f;
    int showCascades = 0;
    int _pad = 0;
};
static_assert(sizeof(ShadowData) == 256 + 16 + 16, "ShadowData std140 size");
static_assert(offsetof(ShadowData, cascadePlaneDistances) == 256, "ShadowData splits offset");

LightsData PackLights(const LightFrameData& src);
ShadowData PackShadows(const LightFrameData& src);

class Manager {
public:
    Manager() = default;
    ~Manager();

    Manager(const Manager&) = delete;
    Manager& operator=(const Manager&) = delete;

    void Init();
    void UploadFrame(const FrameData& d);
    void UploadLights(const LightsData& d);
    void UploadShadows(const ShadowData& d);
    void BindForDraw() const;

    // Call after shader compile / hot-reload
    static void BindShaderBlocks(unsigned int program);

private:
    GLuint frameUbo = 0;
    GLuint lightsUbo = 0;
    GLuint shadowUbo = 0;
    bool ready = false;
};

} // namespace UBO

#endif
