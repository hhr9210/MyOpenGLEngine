// Shared std140 UBO declarations (binding 0/1/2)
layout(std140) uniform FrameBlock {
    mat4 view;
    mat4 projection;
    vec4 camPos;
    float ambientIntensity;
    float bloomThreshold;
    float _framePad0;
    float _framePad1;
};

layout(std140) uniform LightsBlock {
    vec4 lightPositionRange[8];
    vec4 lightColorType[8];
    vec4 lightDirectionPad[8];
    vec4 lightSpotData[8];
    vec4 dirDirection; // xyz + w=hasDirectional
    vec4 dirColor;
    int localCount;
    int _lightsPad0;
    int _lightsPad1;
    int _lightsPad2;
};

layout(std140) uniform ShadowBlock {
    mat4 lightSpaceMatrices[4];
    vec4 cascadePlaneDistances; // packed 4 splits
    int cascadeCount;
    float shadowBias;
    int showCascades;
    int _shadowPad;
};
