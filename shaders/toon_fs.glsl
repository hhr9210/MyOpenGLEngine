#version 330 core
// Cel shading. Fixed-width bands (not fwidth) for temporal stability while moving.
// No shadow-map sampling — PCF acne shows up as sparkling speckles on toon surfaces.
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
layout (location = 2) out vec4 gNormal;

in vec3 FragPos;
in vec3 Normal;
in vec3 ViewNormal;
in vec2 TexCoords;
in vec4 FragPosLightSpace;

#include "ubo_blocks.glsl"

uniform vec3 objectColor;
uniform vec3 shadowTint;
uniform vec3 specularColor;
uniform float shadeThreshold;
uniform float specularSmoothness;
uniform float specularThreshold;

uniform sampler2D diffuseMap;
uniform bool useDiffuseMap;
uniform float opacity;

const float kShadeFeather = 0.04;
const float kSpecFeather  = 0.08;

float ToonDiffuse(float ndotl)
{
    return smoothstep(shadeThreshold - kShadeFeather, shadeThreshold + kShadeFeather, ndotl);
}

float ToonSpecular(vec3 normal, vec3 lightDir, vec3 viewDir)
{
    vec3 halfDir = normalize(lightDir + viewDir);
    float ndoth = max(dot(normal, halfDir), 0.0);
    float spec = pow(ndoth, clamp(specularSmoothness, 8.0, 64.0));
    return smoothstep(specularThreshold - kSpecFeather, specularThreshold + kSpecFeather, spec);
}

void main()
{
    vec3 baseColor = objectColor;
    float alpha = opacity;
    if (useDiffuseMap) {
        vec4 diffSample = texture(diffuseMap, TexCoords);
        baseColor = diffSample.rgb * objectColor;
        alpha *= diffSample.a;
    }

    vec3 N = normalize(Normal);
    vec3 V = normalize(camPos.xyz - FragPos);

    float litAmount = 0.0;
    vec3 lightTint = vec3(0.0);
    vec3 specTint = vec3(0.0);

    if (dirDirection.w > 0.5) {
        vec3 L = normalize(-dirDirection.xyz);
        float ndotl = dot(N, L);
        float band = ToonDiffuse(ndotl);
        litAmount = band;
        lightTint = dirColor.xyz * band;
        specTint = dirColor.xyz * ToonSpecular(N, L, V) * band;
    }

    vec3 fill = vec3(0.0);
    for (int i = 0; i < localCount; ++i) {
        vec3 Lvec = lightPositionRange[i].xyz - FragPos;
        float distance = length(Lvec);
        float lightRange = lightPositionRange[i].w;
        if (distance > lightRange && lightRange > 0.0)
            continue;

        vec3 L = Lvec / max(distance, 0.0001);
        float attenuation = 1.0 / (1.0 + 0.09 * distance + 0.032 * distance * distance);
        float window = 1.0 - pow(clamp(distance / max(lightRange, 0.001), 0.0, 1.0), 4.0);
        attenuation *= window * window;

        if (int(lightColorType[i].w + 0.5) == 1) {
            float theta = dot(L, normalize(-lightDirectionPad[i].xyz));
            float epsilon = lightSpotData[i].x - lightSpotData[i].y;
            float spot = clamp((theta - lightSpotData[i].y) / max(epsilon, 0.0001), 0.0, 1.0);
            attenuation *= spot;
        }

        float ndotl = max(dot(N, L), 0.0);
        fill += lightColorType[i].xyz * ndotl * attenuation * 0.15;
    }

    float amb = max(ambientIntensity, 0.05);
    vec3 shadeColor = baseColor * shadowTint * amb;
    vec3 litColor = baseColor * max(lightTint + fill, vec3(amb * 0.35));
    vec3 result = mix(shadeColor, litColor, clamp(litAmount, 0.0, 1.0));
    result += specularColor * specTint;

    FragColor = vec4(result, alpha);
    gNormal = vec4(normalize(ViewNormal), 0.9); // matte — SSR mostly skipped
    BrightColor = vec4(0.0);
}
