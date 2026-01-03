#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D screenTexture;
uniform sampler2D bloomBlur;
uniform sampler2D depthTexture;
uniform sampler2D normalTexture;
uniform bool bloom;
uniform float bloomIntensity;
uniform float exposure;
uniform float gamma = 2.2;
uniform bool useFXAA;
uniform vec2 resolution;
uniform vec2 texCoordScale;

uniform mat4 invViewProj;
uniform mat4 viewProj;
uniform mat4 view;
uniform mat4 projection;
uniform vec3 camPos;
uniform float nearPlane;
uniform float farPlane;

uniform bool useSSR;
uniform float ssrIntensity;
uniform int ssrMaxSteps;
uniform float ssrStepSize;
uniform float ssrMaxDistance;
uniform float ssrThickness;
uniform float ssrFresnelPower;
uniform float ssrEdgeFade;
uniform float ssrRayBias;

uniform bool useVolumetricFog;
uniform vec3 volFogColor;
uniform float volFogDensity;
uniform float volFogStartDistance;
uniform float volFogMaxDistance;
uniform float volFogHeight;
uniform float volFogHeightFalloff;
uniform float volFogIntensity;
uniform int volFogSteps;
uniform float volFogNoiseScale;
uniform float volFogNoiseStrength;
uniform float volFogNoiseSpeed;
uniform vec3 volFogWindDir;
uniform float timeSeconds;

vec3 GetSceneColorNoSSR(vec2 uv) {
    vec3 hdrColor = texture(screenTexture, uv).rgb;      
    vec3 bloomColor = texture(bloomBlur, uv).rgb;
    
    if(bloom)
        hdrColor += bloomColor * bloomIntensity; // additive blending
    
    // tone mapping
    vec3 result = vec3(1.0) - exp(-hdrColor * exposure);
    
    // also gamma correct       
    result = pow(result, vec3(1.0 / gamma));
    
    return result;
}

vec3 GetViewPos(vec2 uv, float depth01) {
    vec2 ndc = uv * 2.0 - 1.0;
    // In OpenGL: clip z is [-1, 1] if glDepthRange(-1,1) but usually depth buffer is 0..1
    // Standard approach: z_ndc = depth01 * 2.0 - 1.0
    float z_ndc = depth01 * 2.0 - 1.0;
    vec4 clip = vec4(ndc, z_ndc, 1.0);
    vec4 viewSpace = inverse(projection) * clip;
    return viewSpace.xyz / viewSpace.w;
}

vec3 ReconstructWorldPos(vec2 uv, float depth01)
{
    vec2 ndc = uv * 2.0 - 1.0;
    float z = depth01 * 2.0 - 1.0;
    vec4 clip = vec4(ndc, z, 1.0);
    vec4 world = invViewProj * clip;
    world.xyz /= world.w;
    return world.xyz;
}

vec3 GetWorldNormal(vec2 uv) {
    vec3 viewNormal = texture(normalTexture, uv).rgb;
    if (length(viewNormal) < 0.1) return vec3(0.0, 1.0, 0.0); // Fallback
    mat3 invView3 = mat3(inverse(view));
    return normalize(invView3 * viewNormal);
}

bool SSRTrace(vec3 startWorld, vec3 reflectDir, out vec2 hitUV)
{
    float thickness = max(0.1, ssrThickness);
    
    // Adaptive step size parameters
    float initialStep = max(0.05, ssrStepSize);
    int steps = ssrMaxSteps;
    
    vec3 currentPos = startWorld;
    
    for(int i = 0; i < steps; ++i)
    {
        // Adaptive step size based on distance from camera to maintain constant screen-space step
        float distToCam = distance(currentPos, camPos);
        float stepSize = initialStep * (1.0 + distToCam * 0.2); 
        
        currentPos += reflectDir * stepSize;
        
        vec4 viewPos = view * vec4(currentPos, 1.0);
        vec4 clip = projection * viewPos;
        if (clip.w <= 0.0) continue;
        
        vec3 ndc = clip.xyz / clip.w;
        vec2 uv = ndc.xy * 0.5 + 0.5;
        
        if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) continue;
        
        float depth01 = texture(depthTexture, uv).r;
        if (depth01 >= 0.99999) continue; // Ignore skybox
        
        vec3 sampleWorld = ReconstructWorldPos(uv, depth01);
        
        float distRay = distance(currentPos, camPos);
        float distSample = distance(sampleWorld, camPos);
        
        // Check if ray is behind the sample (distRay > distSample)
        // and within thickness
        float diff = distRay - distSample;
        
        if (diff > 0.0 && diff < thickness) {
            // Binary Search Refinement
            vec3 p1 = currentPos - reflectDir * stepSize;
            vec3 p2 = currentPos;
            vec3 midPos;
            hitUV = uv; // Default hit

            for(int k=0; k<16; ++k) { // Increased iterations for better precision
                midPos = (p1 + p2) * 0.5;
                
                vec4 viewPosMid = view * vec4(midPos, 1.0);
                vec4 clipMid = projection * viewPosMid;
                if (clipMid.w <= 0.0) break;
                
                vec3 ndcMid = clipMid.xyz / clipMid.w;
                vec2 uvMid = ndcMid.xy * 0.5 + 0.5;
                
                if (uvMid.x < 0.0 || uvMid.x > 1.0 || uvMid.y < 0.0 || uvMid.y > 1.0) break;
                
                float depthMid = texture(depthTexture, uvMid).r;
                vec3 sampleWorldMid = ReconstructWorldPos(uvMid, depthMid);
                
                float dRay = distance(midPos, camPos);
                float dSample = distance(sampleWorldMid, camPos);
                float dDiff = dRay - dSample;
                
                if (dDiff > 0.0) {
                    // We are behind the surface, try to go shallower
                    p2 = midPos;
                    hitUV = uvMid; 
                } else {
                    // We are in front, try to go deeper
                    p1 = midPos;
                }
                
                if (abs(dDiff) < 0.01) break; // Early exit if close enough
            }
            return true;
        }
    }
    return false;
}

vec3 ApplySSR(vec3 baseColor, vec2 uv)
{
    if (!useSSR) return baseColor;
    float intensity = clamp(ssrIntensity, 0.0, 1.0);
    if (intensity <= 0.0) return baseColor;

    float depth01 = texture(depthTexture, uv).r;
    if (depth01 >= 0.999999) return baseColor;

    vec3 worldPos = ReconstructWorldPos(uv, depth01);
    vec3 worldNormal = GetWorldNormal(uv);
    
    // Calculate geometric normal to prevent self-intersection when shading normal points into the surface
    vec3 fdx = dFdx(worldPos);
    vec3 fdy = dFdy(worldPos);
    vec3 geometricNormal = normalize(cross(fdy, fdx)); // Right-handed system usually fdy x fdx or fdx x fdy depending on winding
    if (dot(geometricNormal, worldNormal) < 0.0) geometricNormal = -geometricNormal; // Ensure alignment

    vec3 viewDir = normalize(worldPos - camPos);
    
    // Reflect
    vec3 reflectDir = reflect(viewDir, worldNormal);
    
    // Prevent rays from going "underground" (into the geometric surface)
    if (dot(reflectDir, geometricNormal) <= 0.01) return baseColor;

    vec2 hitUV;
    // Start slightly offset along the geometric normal to avoid acne, plus the bias along reflection
    vec3 startPos = worldPos + geometricNormal * max(0.02, ssrRayBias);
    
    if (SSRTrace(startPos, reflectDir, hitUV)) {
        vec3 hitColor = GetSceneColorNoSSR(hitUV);
        
        float fresnel = pow(1.0 - max(dot(-viewDir, worldNormal), 0.0), max(1.0, ssrFresnelPower));
        
        // Edge fade
        vec2 dCoords = smoothstep(0.2, 0.6, abs(vec2(0.5, 0.5) - hitUV));
        float screenEdgeFactor = clamp(1.0 - (dCoords.x + dCoords.y), 0.0, 1.0);
        
        float alpha = intensity * fresnel * screenEdgeFactor;
        return mix(baseColor, hitColor, clamp(alpha, 0.0, 1.0));
    }
    
    return baseColor;
}

float hash31(vec3 p)
{
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float noise3(vec3 p)
{
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);

    float n000 = hash31(i + vec3(0, 0, 0));
    float n100 = hash31(i + vec3(1, 0, 0));
    float n010 = hash31(i + vec3(0, 1, 0));
    float n110 = hash31(i + vec3(1, 1, 0));
    float n001 = hash31(i + vec3(0, 0, 1));
    float n101 = hash31(i + vec3(1, 0, 1));
    float n011 = hash31(i + vec3(0, 1, 1));
    float n111 = hash31(i + vec3(1, 1, 1));

    float nx00 = mix(n000, n100, f.x);
    float nx10 = mix(n010, n110, f.x);
    float nx01 = mix(n001, n101, f.x);
    float nx11 = mix(n011, n111, f.x);

    float nxy0 = mix(nx00, nx10, f.y);
    float nxy1 = mix(nx01, nx11, f.y);
    return mix(nxy0, nxy1, f.z);
}

float fbm(vec3 p)
{
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * noise3(p);
        p = p * 2.02 + vec3(17.0, 13.0, 11.0);
        a *= 0.5;
    }
    return v;
}

vec3 ApplyVolumetricFog(vec3 color, vec2 uv)
{
    if (!useVolumetricFog) return color;

    float depth01 = texture(depthTexture, uv).r;
    float maxDist = max(0.0, volFogMaxDistance);
    float startDist = max(0.0, volFogStartDistance);

    vec3 worldPos = ReconstructWorldPos(uv, depth01);
    vec3 dir;
    float dist;

    if (depth01 >= 0.999999) {
        vec3 farWorld = ReconstructWorldPos(uv, 1.0);
        dir = normalize(farWorld - camPos);
        dist = maxDist;
    } else {
        vec3 toP = worldPos - camPos;
        dist = length(toP);
        dir = (dist > 1e-6) ? (toP / dist) : vec3(0.0, 0.0, -1.0);
    }

    float fogDist = clamp(dist - startDist, 0.0, maxDist);
    if (fogDist <= 0.0) return color;

    int steps = clamp(volFogSteps, 4, 96);
    float stepLen = fogDist / float(steps);
    float accum = 0.0;

    vec3 windDir = normalize(volFogWindDir);
    vec3 wind = windDir * (timeSeconds * volFogNoiseSpeed);

    for (int i = 0; i < steps; ++i)
    {
        float t = (float(i) + 0.5) * stepLen;
        vec3 p = camPos + dir * (startDist + t);
        float h = p.y - volFogHeight;
        float heightFactor = exp(-h * volFogHeightFalloff);
        float baseDensity = max(0.0, volFogDensity) * heightFactor;

        float s = max(0.0001, volFogNoiseScale);
        vec3 p0 = p * s + wind;
        vec3 warp = vec3(
            fbm(p0 + vec3(0.0, 0.0, 0.0)),
            fbm(p0 + vec3(31.0, 17.0, 11.0)),
            fbm(p0 + vec3(19.0, 23.0, 29.0))
        );
        p0 += (warp - 0.5) * (0.8 + 1.8 * clamp(volFogNoiseStrength, 0.0, 2.0));

        float n = fbm(p0);
        float cloud = smoothstep(0.38, 0.88, n);
        cloud = pow(cloud, 0.7);
        float strength01 = clamp(volFogNoiseStrength, 0.0, 2.0) * 0.5;
        float densityMul = mix(1.0, mix(0.08, 3.6, cloud), strength01);
        float density = baseDensity * densityMul;

        accum += density * stepLen;
    }

    float fogAmount = 1.0 - exp(-accum * max(0.0, volFogIntensity));
    fogAmount = clamp(fogAmount, 0.0, 1.0);
    return mix(color, volFogColor, fogAmount);
}

#ifndef FXAA_REDUCE_MIN
    #define FXAA_REDUCE_MIN   (1.0/ 128.0)
#endif
#ifndef FXAA_REDUCE_MUL
    #define FXAA_REDUCE_MUL   (1.0/ 8.0)
#endif
#ifndef FXAA_SPAN_MAX
    #define FXAA_SPAN_MAX     8.0
#endif

vec3 applyFXAA(vec2 fragCoord, vec2 resolution) {
    vec3 rgbNW = GetSceneColorNoSSR(fragCoord + (vec2(-1.0, -1.0) / resolution));
    vec3 rgbNE = GetSceneColorNoSSR(fragCoord + (vec2(1.0, -1.0) / resolution));
    vec3 rgbSW = GetSceneColorNoSSR(fragCoord + (vec2(-1.0, 1.0) / resolution));
    vec3 rgbSE = GetSceneColorNoSSR(fragCoord + (vec2(1.0, 1.0) / resolution));
    vec3 rgbM  = GetSceneColorNoSSR(fragCoord);

    vec3 luma = vec3(0.299, 0.587, 0.114);
    float lumaNW = dot(rgbNW, luma);
    float lumaNE = dot(rgbNE, luma);
    float lumaSW = dot(rgbSW, luma);
    float lumaSE = dot(rgbSE, luma);
    float lumaM  = dot(rgbM,  luma);

    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));

    vec2 dir;
    dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
    dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * (0.25 * FXAA_REDUCE_MUL), FXAA_REDUCE_MIN);

    float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);

    dir = min(vec2(FXAA_SPAN_MAX, FXAA_SPAN_MAX),
          max(vec2(-FXAA_SPAN_MAX, -FXAA_SPAN_MAX),
          dir * rcpDirMin)) / resolution;

    vec3 rgbA = 0.5 * (
        GetSceneColorNoSSR(fragCoord + dir * (1.0 / 3.0 - 0.5)) +
        GetSceneColorNoSSR(fragCoord + dir * (2.0 / 3.0 - 0.5)));

    vec3 rgbB = rgbA * 0.5 + 0.25 * (
        GetSceneColorNoSSR(fragCoord + dir * -0.5) +
        GetSceneColorNoSSR(fragCoord + dir * 0.5));

    float lumaB = dot(rgbB, luma);

    if ((lumaB < lumaMin) || (lumaB > lumaMax)) {
        return rgbA;
    } else {
        return rgbB;
    }
}

void main()
{             
    vec2 uv = TexCoords * texCoordScale;
    if (useFXAA) {
        vec3 c = applyFXAA(uv, resolution);
        c = ApplySSR(c, uv);
        FragColor = vec4(ApplyVolumetricFog(c, uv), 1.0);
    } else {
        vec3 c = GetSceneColorNoSSR(uv);
        c = ApplySSR(c, uv);
        FragColor = vec4(ApplyVolumetricFog(c, uv), 1.0);
    }
}
