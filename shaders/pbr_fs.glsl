#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
in vec2 TexCoords;
in vec3 WorldPos;
in vec3 Normal;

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
uniform sampler2D shadowMap;
uniform vec3 dirLightDirection;
uniform vec3 dirLightColor;
uniform float ambientIntensity;
uniform float bloomThreshold;
uniform samplerCube skybox;

uniform vec3 camPos;

in vec4 FragPosLightSpace;

const float PI = 3.14159265359;
// ----------------------------------------------------------------------------
float ShadowCalculation(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir)
{
    // perform perspective divide
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    // transform to [0,1] range
    projCoords = projCoords * 0.5 + 0.5;
    // get closest depth value from light's perspective (using [0,1] range fragPosLight as coords)
    float closestDepth = texture(shadowMap, projCoords.xy).r; 
    // get depth of current fragment from light's perspective
    float currentDepth = projCoords.z;
    // check whether current frag pos is in shadow
    float bias = max(0.05 * (1.0 - dot(normal, lightDir)), 0.005);
    // PCF
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for(int x = -1; x <= 1; ++x)
    {
        for(int y = -1; y <= 1; ++y)
        {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r; 
            shadow += currentDepth - bias > pcfDepth  ? 1.0 : 0.0;        
        }    
    }
    shadow /= 9.0;
    
    // keep the shadow at 0.0 when outside the far_plane region of the light's frustum.
    if(projCoords.z > 1.0)
        shadow = 0.0;
        
    return shadow;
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
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 3.0);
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
    vec3 V = normalize(camPos - WorldPos);
    vec2 mainTexCoords = TexCoords;

    if (useHeightMap) {
        mainTexCoords = ParallaxMapping(TexCoords, V);
        if(mainTexCoords.x > 1.0 || mainTexCoords.y > 1.0 || mainTexCoords.x < 0.0 || mainTexCoords.y < 0.0)
            discard;
    }

    vec3 albedoVal = albedo;
    if (useAlbedoMap) albedoVal = pow(texture(albedoMap, mainTexCoords).rgb, vec3(2.2));
    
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
        Lo += (1.0 - shadow) * (kD * albedoVal / PI + specular) * radiance * NdotL;
    }

    // 1. Point Lights (No Shadows)
    for(int i = 0; i < 4; ++i) 
    {
        // calculate per-light radiance
        vec3 L = normalize(lightPositions[i] - WorldPos);
        vec3 H = normalize(V + L);
        float distance = length(lightPositions[i] - WorldPos);
        float attenuation = 1.0 / (distance * distance);
        vec3 radiance = lightColors[i] * attenuation;

        // Cook-Torrance BRDF
        float NDF = DistributionGGX(N, H, roughnessVal);   
        float G   = GeometrySmith(N, V, L, roughnessVal);      
        vec3 F    = fresnelSchlick(max(dot(H, V), 0.0), F0);
           
        vec3 numerator    = NDF * G * F; 
        float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001; // + 0.0001 to prevent divide by zero
        vec3 specular = numerator / denominator;
        
        // kS is equal to Fresnel
        vec3 kS = F;
        // for energy conservation, the diffuse and specular light can't
        // be above 1.0 (unless the surface emits light); to preserve this
        // relationship the diffuse component (kD) should equal 1.0 - kS.
        vec3 kD = vec3(1.0) - kS;
        // multiply kD by the inverse metalness such that only non-metals 
        // have diffuse lighting, or a linear blend if partly metal (pure metals
        // have no diffuse light).
        kD *= 1.0 - metallicVal;	  

        // scale light by NdotL
        float NdotL = max(dot(N, L), 0.0);        

        // add to outgoing radiance Lo
        Lo += (kD * albedoVal / PI + specular) * radiance * NdotL;  // note that we already multiplied the BRDF by the Fresnel (kS) so we won't multiply by kS again
    }   
    
    // ambient lighting (note that the next IBL tutorial will replace 
    // this ambient lighting with environment lighting).
    // vec3 ambient = vec3(0.03) * albedoVal * aoVal;

    // Ambient IBL
    vec3 F = fresnelSchlick(max(dot(N, V), 0.0), F0);
    vec3 kS = F;
    vec3 kD = 1.0 - kS;
    kD *= 1.0 - metallicVal;
    
    // Diffuse IBL
    // Use a very high mip level to simulate irradiance (diffuse)
    // Assuming skybox has mipmaps generated
    vec3 irradiance = textureLod(skybox, N, 8.0).rgb; 
    vec3 diffuse = irradiance * albedoVal;
    
    // Specular IBL
    vec3 R = reflect(-V, N);
    const float MAX_REFLECTION_LOD = 8.0; // Depends on how many mips were generated (usually log2(size))
    // Approximate roughness by selecting mip level
    vec3 prefilteredColor = textureLod(skybox, R, roughnessVal * MAX_REFLECTION_LOD).rgb;
    // We don't have BRDF LUT, so we approximate the split sum:
    // specular = prefilteredColor * (F * scale + bias)
    // Simplified: specular = prefilteredColor * kS
    vec3 specularIBL = prefilteredColor * kS; // kS is Fresnel

    vec3 ambient = (kD * diffuse + specularIBL) * aoVal * ambientIntensity;
    
    vec3 color = ambient + Lo;

    // HDR tonemapping (handled in screen shader now, but kept here if direct output)
    // color = color / (color + vec3(1.0));
    // gamma correct
    // color = pow(color, vec3(1.0/2.2)); 

    // Output with high brightness allowed for bloom
    FragColor = vec4(color, 1.0);

    // check whether result is higher than some threshold, if so, output as threshold color
    float brightness = dot(color, vec3(0.2126, 0.7152, 0.0722));
    if(brightness > bloomThreshold)
        BrightColor = vec4(color, 1.0);
    else
        BrightColor = vec4(0.0, 0.0, 0.0, 1.0);
}