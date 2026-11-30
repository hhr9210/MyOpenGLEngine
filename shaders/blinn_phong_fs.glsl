#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
layout (location = 2) out vec4 gNormal;

in vec3 FragPos;
in vec3 Normal;
in vec3 ViewNormal;
in vec2 TexCoords;

uniform vec3 objectColor;
uniform bool usePattern;
uniform sampler2D diffuseMap;
uniform sampler2D normalMap;
uniform bool useDiffuseMap;
uniform bool useNormalMap;

uniform sampler2DArray shadowMap;
uniform samplerCube skybox;
uniform float shininess;
uniform float opacity;

#include "shadow_common.glsl"

vec3 getNormalFromMap()
{
    vec3 tangentNormal = texture(normalMap, TexCoords).xyz * 2.0 - 1.0;
    vec3 Q1  = dFdx(FragPos);
    vec3 Q2  = dFdy(FragPos);
    vec2 st1 = dFdx(TexCoords);
    vec2 st2 = dFdy(TexCoords);
    vec3 N   = normalize(Normal);
    vec3 T  = normalize(Q1*st2.t - Q2*st1.t);
    vec3 B  = -normalize(cross(N, T));
    mat3 TBN = mat3(T, B, N);
    return normalize(TBN * tangentNormal);
}

void main() {
    vec3 finalColor = objectColor;
    float alpha = opacity;
    if (useDiffuseMap) {
        vec4 diffSample = texture(diffuseMap, TexCoords);
        finalColor = diffSample.rgb;
        alpha *= diffSample.a;
    }

    if (usePattern && !useDiffuseMap) {
        float scale = 10.0;
        float check = mod(floor(TexCoords.x * scale) + floor(TexCoords.y * scale), 2.0);
        vec3 patternColor = (check == 0.0) ? vec3(0.2) : vec3(0.8);
        finalColor = patternColor * objectColor;
    }

    vec3 norm = normalize(Normal);
    if (useNormalMap)
        norm = getNormalFromMap();
    vec3 viewDir = normalize(camPos.xyz - FragPos);

    vec3 ambient = ambientIntensity * finalColor;
    vec3 localLightResult = vec3(0.0);

    for (int i = 0; i < localCount; ++i) {
        vec3 Lvec = lightPositionRange[i].xyz - FragPos;
        float distance = length(Lvec);
        float lightRange = lightPositionRange[i].w;
        if (distance > lightRange && lightRange > 0.0)
            continue;

        vec3 lightDir = Lvec / max(distance, 0.0001);
        float attenuation = 1.0 / (1.0 + 0.09 * distance + 0.032 * distance * distance);
        float window = 1.0 - pow(clamp(distance / max(lightRange, 0.001), 0.0, 1.0), 4.0);
        attenuation *= window * window;

        if (int(lightColorType[i].w + 0.5) == 1) {
            float theta = dot(lightDir, normalize(-lightDirectionPad[i].xyz));
            float epsilon = lightSpotData[i].x - lightSpotData[i].y;
            float spot = clamp((theta - lightSpotData[i].y) / max(epsilon, 0.0001), 0.0, 1.0);
            attenuation *= spot;
        }

        float diff = max(dot(norm, lightDir), 0.0);
        vec3 diffuse = diff * lightColorType[i].xyz;
        vec3 halfwayDir = normalize(lightDir + viewDir);
        float spec = pow(max(dot(norm, halfwayDir), 0.0), shininess);
        vec3 specular = spec * lightColorType[i].xyz;
        localLightResult += (diffuse + specular) * finalColor * attenuation;
    }

    vec3 dirLightResult = vec3(0.0);
    if (dirDirection.w > 0.5) {
        vec3 dirLightDir = normalize(-dirDirection.xyz);
        float diffDir = max(dot(norm, dirLightDir), 0.0);
        vec3 diffuseDir = diffDir * dirColor.xyz;
        vec3 halfwayDirDir = normalize(dirLightDir + viewDir);
        float specDir = pow(max(dot(norm, halfwayDirDir), 0.0), shininess);
        vec3 specularDir = specDir * dirColor.xyz;
        float shadow = ShadowCalculation(FragPos, norm, dirLightDir, shadowMap);
        dirLightResult = (1.0 - shadow) * (diffuseDir + specularDir) * finalColor;
    }

    vec3 result = ambient + localLightResult + dirLightResult;

    vec3 R = reflect(-viewDir, norm);
    float lod = max(0.0, 8.0 - log2(shininess));
    vec3 reflectionColor = textureLod(skybox, R, lod).rgb;
    float fresnel = pow(1.0 - max(dot(norm, viewDir), 0.0), 3.0);
    float reflectFactor = clamp(shininess / 128.0, 0.0, 1.0) * 0.5 + fresnel * 0.5;
    reflectionColor *= 0.3;
    result = mix(result, reflectionColor, clamp(reflectFactor, 0.0, 0.8));
    if (showCascades != 0)
        result = mix(result, CascadeDebugColor(FragPos), 0.35);

    FragColor = vec4(result, alpha);
    // Approximate roughness from shininess for SSR
    float roughApprox = clamp(1.0 - shininess / 128.0, 0.05, 1.0);
    gNormal = vec4(normalize(ViewNormal), roughApprox);

    float brightness = dot(result, vec3(0.2126, 0.7152, 0.0722));
    if (brightness > bloomThreshold)
        BrightColor = vec4(result * alpha, 1.0);
    else
        BrightColor = vec4(0.0, 0.0, 0.0, 1.0);
}

