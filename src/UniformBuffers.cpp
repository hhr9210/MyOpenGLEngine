#include "UniformBuffers.h"
#include <cstring>

namespace UBO {

Manager::~Manager() {
    if (frameUbo) glDeleteBuffers(1, &frameUbo);
    if (lightsUbo) glDeleteBuffers(1, &lightsUbo);
    if (shadowUbo) glDeleteBuffers(1, &shadowUbo);
}

void Manager::Init() {
    if (ready) return;
    glGenBuffers(1, &frameUbo);
    glGenBuffers(1, &lightsUbo);
    glGenBuffers(1, &shadowUbo);

    glBindBuffer(GL_UNIFORM_BUFFER, frameUbo);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(FrameData), nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_UNIFORM_BUFFER, lightsUbo);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(LightsData), nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_UNIFORM_BUFFER, shadowUbo);
    glBufferData(GL_UNIFORM_BUFFER, sizeof(ShadowData), nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);

    glBindBufferBase(GL_UNIFORM_BUFFER, Binding::Frame, frameUbo);
    glBindBufferBase(GL_UNIFORM_BUFFER, Binding::Lights, lightsUbo);
    glBindBufferBase(GL_UNIFORM_BUFFER, Binding::Shadow, shadowUbo);
    ready = true;
}

void Manager::UploadFrame(const FrameData& d) {
    if (!ready) Init();
    glBindBuffer(GL_UNIFORM_BUFFER, frameUbo);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(FrameData), &d);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

void Manager::UploadLights(const LightsData& d) {
    if (!ready) Init();
    glBindBuffer(GL_UNIFORM_BUFFER, lightsUbo);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(LightsData), &d);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

void Manager::UploadShadows(const ShadowData& d) {
    if (!ready) Init();
    glBindBuffer(GL_UNIFORM_BUFFER, shadowUbo);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(ShadowData), &d);
    glBindBuffer(GL_UNIFORM_BUFFER, 0);
}

void Manager::BindForDraw() const {
    if (!ready) return;
    glBindBufferBase(GL_UNIFORM_BUFFER, Binding::Frame, frameUbo);
    glBindBufferBase(GL_UNIFORM_BUFFER, Binding::Lights, lightsUbo);
    glBindBufferBase(GL_UNIFORM_BUFFER, Binding::Shadow, shadowUbo);
}

void Manager::BindShaderBlocks(unsigned int program) {
    if (!program) return;
    auto bind = [program](const char* name, GLuint binding) {
        GLuint idx = glGetUniformBlockIndex(program, name);
        if (idx != GL_INVALID_INDEX)
            glUniformBlockBinding(program, idx, binding);
    };
    bind("FrameBlock", Binding::Frame);
    bind("LightsBlock", Binding::Lights);
    bind("ShadowBlock", Binding::Shadow);
}

LightsData PackLights(const LightFrameData& src) {
    LightsData d{};
    d.localCount = src.localCount;
    d.dirDirection = glm::vec4(src.dirDirection, src.hasDirectional ? 1.0f : 0.0f);
    d.dirColor = glm::vec4(src.dirColor, 0.0f);
    for (int i = 0; i < LightFrameData::MaxLocalLights; ++i) {
        d.lightPositionRange[i] = glm::vec4(src.positions[i], src.ranges[i]);
        d.lightColorType[i] = glm::vec4(src.colors[i], float(src.types[i]));
        d.lightDirectionPad[i] = glm::vec4(src.directions[i], 0.0f);
        d.lightSpotData[i] = glm::vec4(src.innerCutoffs[i], src.outerCutoffs[i], 0.0f, 0.0f);
    }
    return d;
}

ShadowData PackShadows(const LightFrameData& src) {
    ShadowData d{};
    for (int i = 0; i < LightFrameData::MaxCascades; ++i)
        d.lightSpaceMatrices[i] = src.cascadeMatrices[i];
    d.cascadePlaneDistances = glm::vec4(
        src.cascadeSplits[0], src.cascadeSplits[1],
        src.cascadeSplits[2], src.cascadeSplits[3]);
    d.cascadeCount = src.cascadeCount;
    d.shadowBias = src.shadowBias;
    d.showCascades = src.showCascades ? 1 : 0;
    return d;
}

} // namespace UBO
