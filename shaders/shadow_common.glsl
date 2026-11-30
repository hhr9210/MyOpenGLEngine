#include "ubo_blocks.glsl"

float CascadeSplit(int i)
{
    if (i == 0) return cascadePlaneDistances.x;
    if (i == 1) return cascadePlaneDistances.y;
    if (i == 2) return cascadePlaneDistances.z;
    return cascadePlaneDistances.w;
}

int SelectCascade(vec3 fragWorldPos)
{
    float depthValue = abs((view * vec4(fragWorldPos, 1.0)).z);
    int layer = max(cascadeCount - 1, 0);
    for (int i = 0; i < 4; ++i) {
        if (i >= cascadeCount) break;
        if (depthValue < CascadeSplit(i)) {
            layer = i;
            break;
        }
    }
    return layer;
}

float SampleCascadeShadow(vec3 fragWorldPos, vec3 normal, vec3 lightDir, int layer, sampler2DArray shadowMap)
{
    vec4 fragPosLightSpace = lightSpaceMatrices[layer] * vec4(fragWorldPos, 1.0);
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0)
        return 0.0;

    float currentDepth = projCoords.z;
    float bias = max(shadowBias * 5.0 * (1.0 - dot(normal, lightDir)), shadowBias);

    float shadow = 0.0;
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0).xy);
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(shadowMap, vec3(projCoords.xy + vec2(float(x), float(y)) * texelSize, float(layer))).r;
            shadow += currentDepth - bias > pcfDepth ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

float ShadowCalculation(vec3 fragWorldPos, vec3 normal, vec3 lightDir, sampler2DArray shadowMap)
{
    int layer = SelectCascade(fragWorldPos);
    float shadow = SampleCascadeShadow(fragWorldPos, normal, lightDir, layer, shadowMap);

    if (layer < cascadeCount - 1) {
        float depthValue = abs((view * vec4(fragWorldPos, 1.0)).z);
        float split = CascadeSplit(layer);
        float prev = (layer == 0) ? 0.1 : CascadeSplit(layer - 1);
        float band = max((split - prev) * 0.15, 0.25);
        float edge = split - depthValue;
        if (edge < band) {
            float nextShadow = SampleCascadeShadow(fragWorldPos, normal, lightDir, layer + 1, shadowMap);
            float t = 1.0 - clamp(edge / band, 0.0, 1.0);
            shadow = mix(shadow, nextShadow, t);
        }
    }
    return shadow;
}

vec3 CascadeDebugColor(vec3 fragWorldPos)
{
    int layer = SelectCascade(fragWorldPos);
    if (layer == 0) return vec3(1.0, 0.15, 0.15);
    if (layer == 1) return vec3(0.15, 1.0, 0.15);
    if (layer == 2) return vec3(0.15, 0.35, 1.0);
    return vec3(1.0, 1.0, 0.15);
}
