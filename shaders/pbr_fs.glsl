#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
layout (location = 2) out vec4 gNormal;
in vec2 TexCoords;
in vec3 WorldPos;
in vec3 Normal;
in vec3 ViewNormal;

// material parameters
uniform vec3 albedo;
uniform float metallic;
uniform float roughness;
uniform float ao;

uniform sampler2D albedoMap;
uniform sampler2D normalMap;
uniform sampler2D metallicMap;
uniform sampler2D roughnessMap;
uniform sampler2D aoMap;
uniform sampler2D heightMap; // Height/Displacement Map

uniform bool useAlbedoMap;
uniform bool useNormalMap;
uniform bool useMetallicMap;
uniform bool useRoughnessMap;
uniform bool useAOMap;
uniform bool useHeightMap;

uniform float heightScale;
uniform float normalStrength; // Control normal map intensity
uniform float opacity;

uniform sampler2DArray shadowMap;
uniform samplerCube skybox;
uniform samplerCube irradianceMap;
uniform samplerCube prefilterMap;
uniform sampler2D brdfLUT;

#include "shadow_common.glsl"

const float PI = 3.14159265359;
// ----------------------------------------------------------------------------
float DistributionGGX(vec3 N, vec3 H, float roughness)
{
    float a = roughness*roughness;
    float a2 = a*a;
    float NdotH = max(dot(N, H), 0.0);
    float NdotH2 = NdotH*NdotH;

    float nom   = a2;
    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    denom = PI * denom * denom;

    return nom / denom;
}
// ----------------------------------------------------------------------------
float GeometrySchlickGGX(float NdotV, float roughness)
{
    float r = (roughness + 1.0);
    float k = (r*r) / 8.0;

    float nom   = NdotV;
    float denom = NdotV * (1.0 - k) + k;

    return nom / denom;
}
// ----------------------------------------------------------------------------
float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness)
{
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    float ggx2 = GeometrySchlickGGX(NdotV, roughness);
    float ggx1 = GeometrySchlickGGX(NdotL, roughness);

    return ggx1 * ggx2;
}
// ----------------------------------------------------------------------------
vec3 fresnelSchlick(float cosTheta, vec3 F0)
{
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 fresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness)
{
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 getNormalFromMap(vec2 texCoords)
{
    vec3 tangentNormal = texture(normalMap, texCoords).xyz * 2.0 - 1.0;
    
    // Apply Normal Strength
    // Lerp between geometric normal (0,0,1 in tangent space) and sampled normal
    tangentNormal = mix(vec3(0.0, 0.0, 1.0), tangentNormal, normalStrength);
    tangentNormal = normalize(tangentNormal);

    vec3 Q1  = dFdx(WorldPos);
    vec3 Q2  = dFdy(WorldPos);
    vec2 st1 = dFdx(texCoords);
    vec2 st2 = dFdy(texCoords);

    vec3 N   = normalize(Normal);
    vec3 T  = normalize(Q1*st2.t - Q2*st1.t);
    vec3 B  = -normalize(cross(N, T));
    mat3 TBN = mat3(T, B, N);

    return normalize(TBN * tangentNormal);
}

vec2 ParallaxMapping(vec2 texCoords, vec3 viewDir)
{ 
    // Calculate TBN for Parallax (Approximation using derivatives in fragment shader)
    // Ideally this should be passed from vertex shader, but for now we use dFdx/dFdy
    // Note: This is computationally expensive and less accurate than VS TBN, but works without VS changes.
    // However, to do it correctly in FS, we need to transform ViewDir to Tangent Space.
    
    vec3 Q1  = dFdx(WorldPos);
    vec3 Q2  = dFdy(WorldPos);
    vec2 st1 = dFdx(texCoords);
    vec2 st2 = dFdy(texCoords);

    vec3 N   = normalize(Normal);
    vec3 T  = normalize(Q1*st2.t - Q2*st1.t);
    vec3 B  = -normalize(cross(N, T));
    mat3 TBN = mat3(T, B, N);
    
    // Transform ViewDir to Tangent Space
    // TBN is orthogonal, so transpose is inverse
    vec3 tangentViewDir = normalize(transpose(TBN) * viewDir);

    // Parallax Occlusion Mapping
    const float minLayers = 8.0;
    const float maxLayers = 32.0;
    float numLayers = mix(maxLayers, minLayers, abs(dot(vec3(0.0, 0.0, 1.0), tangentViewDir)));  
    
    float layerDepth = 1.0 / numLayers;
    float currentLayerDepth = 0.0;
    
    // Shift texture coordinates along direction of P
    // Limit the P vector to prevent extreme texture coordinate shifts at grazing angles
    // The divisor tangentViewDir.z can be small, so we don't divide by it directly here,
    // instead we use the projected vector P = V.xy / V.z * scale.
    // To fix artifacts, we can clamp the max offset length or modify the scaling.
    
    vec2 P = tangentViewDir.xy / tangentViewDir.z * heightScale; 
    
    // Optional: Clamp P length to prevent extreme stretching
    // float maxOffset = 0.1; // Maximum UV shift
    // if (length(P) > maxOffset) P = normalize(P) * maxOffset;

    vec2 deltaTexCoords = P / numLayers;
  
    vec2  currentTexCoords     = texCoords;
    float currentDepthMapValue = texture(heightMap, currentTexCoords).r;
      
    while(currentLayerDepth < currentDepthMapValue)
    {
        currentTexCoords -= deltaTexCoords;
        currentDepthMapValue = texture(heightMap, currentTexCoords).r;  
        currentLayerDepth += layerDepth;  
    }
    
    // Parallax Occlusion Mapping (Interpolation)
    vec2 prevTexCoords = currentTexCoords + deltaTexCoords;
    float afterDepth  = currentDepthMapValue - currentLayerDepth;
    float beforeDepth = texture(heightMap, prevTexCoords).r - currentLayerDepth + layerDepth;
 
    float weight = afterDepth / (afterDepth - beforeDepth);
    vec2 finalTexCoords = prevTexCoords * weight + currentTexCoords * (1.0 - weight);

    return finalTexCoords;
}

// ----------------------------------------------------------------------------
void main()
{		
    vec3 V = normalize(camPos.xyz - WorldPos);
    vec2 mainTexCoords = TexCoords;

    if (useHeightMap) {
        mainTexCoords = ParallaxMapping(TexCoords, V);
        if(mainTexCoords.x > 1.0 || mainTexCoords.y > 1.0 || mainTexCoords.x < 0.0 || mainTexCoords.y < 0.0)
            discard;
    }

    vec3 albedoVal = albedo;
    float alpha = opacity;
    if (useAlbedoMap) {
        vec4 albedoSample = texture(albedoMap, mainTexCoords);
        albedoVal = pow(albedoSample.rgb, vec3(2.2));
        alpha *= albedoSample.a;
    }
    
    float metallicVal = metallic;
    if (useMetallicMap) metallicVal = texture(metallicMap, mainTexCoords).r;
    
    float roughnessVal = roughness;
    if (useRoughnessMap) roughnessVal = texture(roughnessMap, mainTexCoords).r;
    
    float aoVal = ao;
    if (useAOMap) aoVal = texture(aoMap, mainTexCoords).r;

    vec3 N = normalize(Normal);
    if (useNormalMap) N = getNormalFromMap(mainTexCoords);

    // calculate reflectance at normal incidence; if dia-electric (like plastic) use F0 
    // of 0.04 and if it's a metal, use the albedo color as F0 (metallic workflow)    
    vec3 F0 = vec3(0.04); 
    F0 = mix(F0, albedoVal, metallicVal);

    // reflectance equation
    vec3 Lo = vec3(0.0);

    // Directional light (shadowed)
    if (dirDirection.w > 0.5) {
        vec3 L = normalize(-dirDirection.xyz);
        vec3 H = normalize(V + L);
        vec3 radiance = dirColor.xyz;

        float NDF = DistributionGGX(N, H, roughnessVal);
        float G   = GeometrySmith(N, V, L, roughnessVal);
        vec3 F    = fresnelSchlick(max(dot(H, V), 0.0), F0);

        vec3 numerator    = NDF * G * F;
        float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;
        vec3 specular = numerator / denominator;

        vec3 kS = F;
        vec3 kD = (vec3(1.0) - kS) * (1.0 - metallicVal);
        float NdotL = max(dot(N, L), 0.0);
        float shadow = ShadowCalculation(WorldPos, N, L, shadowMap);
        Lo += (1.0 - shadow) * (kD * albedoVal / PI + specular) * radiance * NdotL;
    }

    // Point + Spot lights (no shadows)
    for (int i = 0; i < localCount; ++i) {
        vec3 Lvec = lightPositionRange[i].xyz - WorldPos;
        float distance = length(Lvec);
        float lightRange = lightPositionRange[i].w;
        if (distance > lightRange && lightRange > 0.0)
            continue;

        vec3 L = Lvec / max(distance, 0.0001);
        float attenuation = 1.0 / max(distance * distance, 0.0001);
        float window = 1.0 - pow(clamp(distance / max(lightRange, 0.001), 0.0, 1.0), 4.0);
        window = window * window;
        attenuation *= window;

        if (int(lightColorType[i].w + 0.5) == 1) {
            float theta = dot(L, normalize(-lightDirectionPad[i].xyz));
            float epsilon = lightSpotData[i].x - lightSpotData[i].y;
            float intensitySpot = clamp((theta - lightSpotData[i].y) / max(epsilon, 0.0001), 0.0, 1.0);
            attenuation *= intensitySpot;
        }

        vec3 radiance = lightColorType[i].xyz * attenuation;
        if (length(radiance) < 0.00001)
            continue;

        vec3 H = normalize(V + L);
        float NDF = DistributionGGX(N, H, roughnessVal);
        float G   = GeometrySmith(N, V, L, roughnessVal);
        vec3 F    = fresnelSchlick(max(dot(H, V), 0.0), F0);

        vec3 numerator    = NDF * G * F;
        float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;
        vec3 specular = numerator / denominator;

        vec3 kS = F;
        vec3 kD = (vec3(1.0) - kS) * (1.0 - metallicVal);
        float NdotL = max(dot(N, L), 0.0);
        Lo += (kD * albedoVal / PI + specular) * radiance * NdotL;
    }

    
    // Split-sum IBL (irradiance + prefiltered specular + BRDF LUT)
    vec3 F = fresnelSchlickRoughness(max(dot(N, V), 0.0), F0, roughnessVal);
    vec3 kS = F;
    vec3 kD = 1.0 - kS;
    kD *= 1.0 - metallicVal;

    vec3 irradiance = texture(irradianceMap, N).rgb;
    vec3 diffuse = irradiance * albedoVal;

    vec3 R = reflect(-V, N);
    const float MAX_REFLECTION_LOD = 4.0;
    vec3 prefilteredColor = textureLod(prefilterMap, R, roughnessVal * MAX_REFLECTION_LOD).rgb;
    vec2 brdf = texture(brdfLUT, vec2(max(dot(N, V), 0.0), roughnessVal)).rg;
    vec3 specularIBL = prefilteredColor * (F * brdf.x + brdf.y);

    vec3 ambient = (kD * diffuse + specularIBL) * aoVal * ambientIntensity;
    
    vec3 color = ambient + Lo;
    if (showCascades != 0)
        color = mix(color, CascadeDebugColor(WorldPos), 0.35);

    FragColor = vec4(color, alpha);
    gNormal = vec4(normalize(ViewNormal), roughnessVal); // a = roughness for SSR

    float brightness = dot(color, vec3(0.2126, 0.7152, 0.0722));
    if(brightness > bloomThreshold)
        BrightColor = vec4(color * alpha, 1.0);
    else
        BrightColor = vec4(0.0, 0.0, 0.0, 1.0);
}