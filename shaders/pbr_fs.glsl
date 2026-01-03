#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
in vec2 TexCoords;
in vec3 WorldPos;
in vec3 Normal;
in mat3 TBN;
in vec3 TangentViewPos;
in vec3 TangentFragPos;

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

// lights
uniform vec3 lightPositions[4];
uniform vec3 lightColors[4];
uniform float lightRadii[4];
uniform sampler2D shadowMap;
uniform int shadowMode;
uniform int pcssSamples;
uniform float pcssSearchRadius;
uniform float pcssLightSize;
uniform vec3 dirLightDirection;
uniform vec3 dirLightColor;
uniform float ambientIntensity;
uniform float bloomThreshold;
uniform samplerCube skybox;
uniform samplerCube irradianceMap;
uniform samplerCube prefilterMap;
uniform sampler2D brdfLUT;

uniform float opacity = 1.0;
uniform sampler2D ssaoMap; // New SSAO texture
uniform bool useSSAO;      // Flag to toggle SSAO

uniform vec3 camPos;

in vec4 FragPosLightSpace;

const float PI = 3.14159265359;
// ----------------------------------------------------------------------------
const vec2 POISSON_DISK[16] = vec2[](
    vec2(-0.94201624, -0.39906216),
    vec2(0.94558609, -0.76890725),
    vec2(-0.09418410, -0.92938870),
    vec2(0.34495938, 0.29387760),
    vec2(-0.91588581, 0.45771432),
    vec2(-0.81544232, -0.87912464),
    vec2(-0.38277543, 0.27676845),
    vec2(0.97484398, 0.75648379),
    vec2(0.44323325, -0.97511554),
    vec2(0.53742981, -0.47373420),
    vec2(-0.26496911, -0.41893023),
    vec2(0.79197514, 0.19090188),
    vec2(-0.24188840, 0.99706507),
    vec2(-0.81409955, 0.91437590),
    vec2(0.19984126, 0.78641367),
    vec2(0.14383161, -0.14100790)
);

float ShadowPCF(vec3 projCoords, float bias, float radiusTexels, int sampleCount)
{
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));
    int count = clamp(sampleCount, 1, 16);
    float shadow = 0.0;
    for (int i = 0; i < count; ++i) {
        vec2 offset = POISSON_DISK[i] * radiusTexels * texelSize;
        float pcfDepth = texture(shadowMap, projCoords.xy + offset).r;
        shadow += (projCoords.z - bias > pcfDepth) ? 1.0 : 0.0;
    }
    return shadow / float(count);
}

float ShadowPCF3x3(vec3 projCoords, float bias)
{
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (projCoords.z - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

float FindBlockerAvgDepth(vec3 projCoords, float bias, float searchRadiusTexels, int sampleCount, out int blockerCount)
{
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));
    int count = clamp(sampleCount, 1, 16);
    float sumDepth = 0.0;
    blockerCount = 0;
    for (int i = 0; i < count; ++i) {
        vec2 offset = POISSON_DISK[i] * searchRadiusTexels * texelSize;
        float depth = texture(shadowMap, projCoords.xy + offset).r;
        if (projCoords.z - bias > depth) {
            sumDepth += depth;
            blockerCount++;
        }
    }
    if (blockerCount == 0) return 0.0;
    return sumDepth / float(blockerCount);
}

float ShadowCalculation(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir)
{
    // perform perspective divide
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    // transform to [0,1] range
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0) return 0.0;
    if (projCoords.x < 0.0 || projCoords.x > 1.0 || projCoords.y < 0.0 || projCoords.y > 1.0) return 0.0;

    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.0005);

    if (shadowMode == 0) {
        return ShadowPCF3x3(projCoords, bias);
    }

    int samples = clamp(pcssSamples, 4, 16);
    float searchRadius = max(0.0, pcssSearchRadius);
    int blockerCount = 0;
    float avgBlockerDepth = FindBlockerAvgDepth(projCoords, bias, searchRadius, samples, blockerCount);
    if (blockerCount == 0) return 0.0;

    float penumbra = (projCoords.z - avgBlockerDepth) / max(avgBlockerDepth, 1e-4);
    float filterRadius = clamp(pcssLightSize * penumbra, 0.5, 128.0);
    return ShadowPCF(projCoords, bias, filterRadius, samples);
}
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
    // Seemingly the user wants a more obvious rim light.
    // Standard PBR uses power of 5.0. Lowering to 3.0 makes the transition wider and rim more visible.
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 getNormalFromMap(vec2 texCoords)
{
    vec3 tangentNormal = texture(normalMap, texCoords).xyz * 2.0 - 1.0;

    // DirectX normal map 修正（如果需要）
    // tangentNormal.y *= -1.0;

    // 强度（推荐方式）
    tangentNormal = normalize(mix(vec3(0.0, 0.0, 1.0), tangentNormal, normalStrength));

    return normalize(TBN * tangentNormal);
}

vec2 ParallaxMapping(vec2 texCoords, vec3 viewDir)
{ 
    // viewDir is already in Tangent Space
    vec3 tangentViewDir = viewDir;

    // Parallax Occlusion Mapping
    const float minLayers = 8.0;
    const float maxLayers = 32.0;
    // Adapt layers based on angle
    float numLayers = mix(maxLayers, minLayers, abs(dot(vec3(0.0, 0.0, 1.0), tangentViewDir)));  
    
    float layerDepth = 1.0 / numLayers;
    float currentLayerDepth = 0.0;
    
    // P = V.xy / V.z * heightScale
    // Protect against grazing angles (division by zero)
    vec2 P = tangentViewDir.xy / max(tangentViewDir.z, 0.2) * heightScale; 
    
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

vec3 fresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness)
{
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// ----------------------------------------------------------------------------
void main()
{		
    vec3 V = normalize(camPos - WorldPos);
    vec2 mainTexCoords = TexCoords;

    if (useHeightMap) {
        vec3 tangentViewDir = normalize(TangentViewPos - TangentFragPos);
        mainTexCoords = ParallaxMapping(TexCoords, tangentViewDir);
        // Removed discard to fix holes at UV boundaries (e.g. sphere poles)
        // if(mainTexCoords.x > 1.0 || mainTexCoords.y > 1.0 || mainTexCoords.x < 0.0 || mainTexCoords.y < 0.0)
        //    discard;
    }

    vec3 albedoVal = albedo;
    if (useAlbedoMap) albedoVal = texture(albedoMap, mainTexCoords).rgb;
    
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
    vec3 LoDiffuse = vec3(0.0);
    vec3 LoSpecular = vec3(0.0);
    float specularIBLFactor = 1.0;
    
    // 0. Directional Light (Sun) with Shadows
    {
        vec3 L = normalize(-dirLightDirection);
        vec3 H = normalize(V + L);
        vec3 radiance = dirLightColor; 
        
        // Cook-Torrance BRDF
        float NDF = DistributionGGX(N, H, roughnessVal);   
        float G   = GeometrySmith(N, V, L, roughnessVal);      
        vec3 F    = fresnelSchlick(max(dot(H, V), 0.0), F0);
           
        vec3 numerator    = NDF * G * F; 
        float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001; 
        vec3 specular = numerator / denominator;
        
        vec3 kS = F;
        vec3 kD = vec3(1.0) - kS;
        kD *= 1.0 - metallicVal;	  

        float NdotL = max(dot(N, L), 0.0);        

        float shadow = ShadowCalculation(FragPosLightSpace, N, L);       
        LoDiffuse += (1.0 - shadow) * (kD * albedoVal / PI) * radiance * NdotL;
        LoSpecular += (1.0 - shadow) * specular * radiance * NdotL;

        // Apply Shadow Occlusion to Ambient Specular (IBL)
        specularIBLFactor = 1.0 - shadow;
    }

    // 1. Point Lights (No Shadows)
    for(int i = 0; i < 4; ++i) 
    {
        // calculate per-light radiance
        vec3 L = normalize(lightPositions[i] - WorldPos);
        vec3 H = normalize(V + L);
        float distance = length(lightPositions[i] - WorldPos);
        
        // Inverse Square Law
        float attenuation = 1.0 / (distance * distance);
        
        // Windowing function based on Radius
        float radius = lightRadii[i];
        if (radius > 0.0) {
            float d_div_r = distance / radius;
            float d_div_r4 = d_div_r * d_div_r * d_div_r * d_div_r;
            float window = max(0.0, 1.0 - d_div_r4);
            attenuation *= window * window;
        }

        vec3 radiance = lightColors[i] * attenuation;

        // Cook-Torrance BRDF
        float NDF = DistributionGGX(N, H, roughnessVal);   
        float G   = GeometrySmith(N, V, L, roughnessVal);      
        vec3 F    = fresnelSchlick(max(dot(H, V), 0.0), F0);
           
        vec3 numerator    = NDF * G * F; 
        float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001; 
        vec3 specular = numerator / denominator;
        
        vec3 kS = F;
        vec3 kD = vec3(1.0) - kS;
        kD *= 1.0 - metallicVal;	  

        float NdotL = max(dot(N, L), 0.0);        

        LoDiffuse += (kD * albedoVal / PI) * radiance * NdotL;
        LoSpecular += specular * radiance * NdotL;
    }   
    
    // Ambient IBL
    vec3 F = fresnelSchlickRoughness(max(dot(N, V), 0.0), F0, roughnessVal);
    
    vec3 kS = F;
    vec3 kD = 1.0 - kS;
    kD *= 1.0 - metallicVal;	  
    
    // Sample SSAO
    float ssaoFactor = 1.0;
    if (useSSAO) {
        vec2 screenUV = gl_FragCoord.xy / textureSize(ssaoMap, 0);
        ssaoFactor = texture(ssaoMap, screenUV).r;
    }

    // Diffuse IBL
    vec3 irradiance = texture(irradianceMap, N).rgb;
    vec3 diffuse    = irradiance * albedoVal;
    
    // Specular IBL
    const float MAX_REFLECTION_LOD = 4.0;
    vec3 R = reflect(-V, N);   
    vec3 prefilteredColor = textureLod(prefilterMap, R,  roughnessVal * MAX_REFLECTION_LOD).rgb;    
    vec2 brdf  = texture(brdfLUT, vec2(max(dot(N, V), 0.0), roughnessVal)).rg;
    vec3 specularIBL = prefilteredColor * (F * brdf.x + brdf.y);

    vec3 ambientDiffuse  = kD * diffuse * aoVal * ssaoFactor * ambientIntensity;
    vec3 ambientSpecular = specularIBL * mix(1.0, aoVal, 0.5) * ambientIntensity;

    vec3 totalDiffuse = ambientDiffuse + LoDiffuse;
    vec3 totalSpecular = ambientSpecular + LoSpecular;
    
    // Final color logic for transparency:
    // We want (Diffuse * Opacity + Specular) + Background * (1 - Opacity)
    // The blend function is: Src * 1 + Dst * (1 - SrcAlpha)
    // So SrcRGB should be: Diffuse * Opacity + Specular
    // And SrcAlpha should be: Opacity
    
    // Standard PBR transparency: Diffuse is attenuated by opacity, Specular is not (glass look)
    // or both are attenuated (fade look). Let's do a simple fade for now.
    // GPU Blending (SRC_ALPHA, ONE_MINUS_SRC_ALPHA):
    // Result = FragColor.rgb * FragColor.a + Background.rgb * (1 - FragColor.a)
    // If we want Diffuse, we should output Diffuse.
    // Result = Diffuse * Opacity + Background * (1 - Opacity)
    
    vec3 finalColor = totalDiffuse + totalSpecular;

    // Output with high brightness allowed for bloom
    FragColor = vec4(finalColor, opacity);

    // check whether result is higher than some threshold, if so, output as threshold color
    float brightness = dot(finalColor, vec3(0.2126, 0.7152, 0.0722));
    if(brightness > bloomThreshold)
        BrightColor = vec4(finalColor, 1.0);
    else
        BrightColor = vec4(0.0, 0.0, 0.0, 1.0);
}
