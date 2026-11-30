#version 330 core
// SSR: view-space march with jitter + adaptive thickness, unjittered projection preferred
out vec4 FragColor;
in vec2 TexCoords;

uniform sampler2D sceneColor;
uniform sampler2D gDepth;
uniform sampler2D gNormal; // rgb view-normal, a = roughness

uniform mat4 projection;
uniform mat4 invProjection;
uniform vec2 resolution;
uniform float intensity;
uniform float maxDistance;
uniform float thickness;
uniform int maxSteps;
uniform int binarySteps;
uniform float nearPlane;
uniform float farPlane;

vec3 ReconstructViewPos(vec2 uv, float depth) {
    vec4 clip = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 view = invProjection * clip;
    return view.xyz / max(view.w, 1e-6);
}

float ViewZ(vec3 viewPos) {
    return -viewPos.z; // positive distance along view forward
}

float FresnelSchlick(float cosTheta, float f0) {
    return f0 + (1.0 - f0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Breaks marching bands
float InterleavedGradientNoise(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}

float ScreenEdgeFade(vec2 uv) {
    vec2 d = abs(uv * 2.0 - 1.0);
    // Softer than hard 0.7 cutoff — reduces striping at screen borders
    float fadeX = 1.0 - smoothstep(0.75, 1.0, d.x);
    float fadeY = 1.0 - smoothstep(0.75, 1.0, d.y);
    return fadeX * fadeY;
}

float NearFarFade(float viewZ) {
    float nearF = smoothstep(nearPlane, nearPlane * 4.0, viewZ);
    float farF  = 1.0 - smoothstep(farPlane * 0.72, farPlane * 0.98, viewZ);
    return nearF * farF;
}

bool Project(vec3 viewPos, out vec2 uv, out float ndcZ, out float clipW) {
    vec4 clip = projection * vec4(viewPos, 1.0);
    clipW = clip.w;
    if (clip.w <= 1e-4)
        return false;
    vec3 ndc = clip.xyz / clip.w;
    ndcZ = ndc.z;
    uv = ndc.xy * 0.5 + 0.5;
    // Allow tiny overshoot; hard discard only when clearly off-screen / clipped
    if (uv.x < -0.02 || uv.x > 1.02 || uv.y < -0.02 || uv.y > 1.02)
        return false;
    if (ndc.z < -1.05 || ndc.z > 1.05)
        return false;
    uv = clamp(uv, vec2(0.0), vec2(1.0));
    return true;
}

bool TraceSSR(vec3 origin, vec3 dir, float jitter, out vec2 hitUV, out float hitConfidence) {
    hitConfidence = 0.0;
    hitUV = TexCoords;

    int steps = clamp(maxSteps, 8, 64);
    float t = 0.0;
    // First step jittered so adjacent pixels don't share the same depth slices
    float stepLen = (maxDistance / float(steps)) * mix(0.85, 1.15, jitter);
    t += stepLen * (0.15 + jitter * 0.85);

    float prevDelta = -thickness; // start "in front"
    vec3 prevPos = origin;
    bool crossing = false;
    vec3 hitA = origin;
    vec3 hitB = origin;

    for (int i = 0; i < steps; ++i) {
        // Mildly expanding steps — denser near, fewer far (less banding)
        float grow = 1.0 + float(i) * (0.65 / float(steps));
        t += stepLen * grow;
        if (t > maxDistance)
            break;

        vec3 rayPos = origin + dir * t;

        // Behind camera / crossing near plane in view space
        float rayVZ = ViewZ(rayPos);
        if (rayVZ < nearPlane * 1.05)
            break;

        vec2 uv;
        float ndcZ, clipW;
        if (!Project(rayPos, uv, ndcZ, clipW))
            break;

        float sceneDepth = texture(gDepth, uv).r;
        // Sky / cleared far: no surface — keep going until we leave screen
        if (sceneDepth >= 0.9995) {
            prevPos = rayPos;
            prevDelta = -thickness;
            continue;
        }

        vec3 samplePos = ReconstructViewPos(uv, sceneDepth);
        float sampleVZ = ViewZ(samplePos);

        // Don't stick to the reflector itself
        if (sampleVZ + 0.02 < ViewZ(origin)) {
            // sample closer than origin: possible self-hit / wrong order
        }

        float delta = rayVZ - sampleVZ; // >0 → ray went behind the sampled surface
        // Thickness grows slightly with distance (perspective depth error)
        float thick = thickness * (1.0 + sampleVZ * 0.04);

        if (prevDelta <= 0.0 && delta > 0.0 && delta < thick) {
            crossing = true;
            hitA = prevPos;
            hitB = rayPos;
            break;
        }

        // Overshoot without valid thickness window → miss this cell, continue
        // (avoids accepting huge depth gaps that create "slabs"/bands)
        prevDelta = delta;
        prevPos = rayPos;
    }

    if (!crossing)
        return false;

    // Binary refine the front/back crossing
    vec2 bestUV = TexCoords;
    float bestDelta = 1e6;
    for (int j = 0; j < binarySteps; ++j) {
        vec3 mid = mix(hitA, hitB, 0.5);
        vec2 uv;
        float ndcZ, clipW;
        if (!Project(mid, uv, ndcZ, clipW)) {
            hitB = mid;
            continue;
        }
        float sceneDepth = texture(gDepth, uv).r;
        if (sceneDepth >= 0.9995) {
            hitA = mid;
            continue;
        }
        vec3 samplePos = ReconstructViewPos(uv, sceneDepth);
        float delta = ViewZ(mid) - ViewZ(samplePos);
        float thick = thickness * (1.0 + ViewZ(samplePos) * 0.04);
        if (delta > 0.0) {
            hitB = mid;
            if (delta < thick) {
                bestUV = uv;
                bestDelta = delta;
            }
        } else {
            hitA = mid;
        }
    }

    if (bestDelta > thickness * 2.5)
        return false;

    hitUV = bestUV;

    // Confidence: prefer thin crossings, fade near/far and screen edge
    float sampleDepth = texture(gDepth, hitUV).r;
    if (sampleDepth >= 0.9995)
        return false;
    vec3 hitPos = ReconstructViewPos(hitUV, sampleDepth);
    float hitVZ = ViewZ(hitPos);

    // Reject hits that face away from the ray (backface / wrong slab)
    vec3 hitN = normalize(texture(gNormal, hitUV).rgb);
    if (length(hitN) > 0.01 && dot(hitN, dir) > 0.2)
        return false;

    float travel = length(hitPos - origin);
    float thickFade = 1.0 - clamp(bestDelta / max(thickness * 1.5, 1e-3), 0.0, 1.0);
    hitConfidence = ScreenEdgeFade(hitUV)
                  * NearFarFade(hitVZ)
                  * NearFarFade(ViewZ(origin))
                  * (1.0 - clamp(travel / max(maxDistance, 1e-3), 0.0, 1.0))
                  * mix(0.55, 1.0, thickFade);
    return hitConfidence > 0.02;
}

void main() {
    vec3 scene = texture(sceneColor, TexCoords).rgb;

    float depth = texture(gDepth, TexCoords).r;
    if (depth >= 0.9995) {
        FragColor = vec4(scene, 1.0);
        return;
    }

    vec4 nSample = texture(gNormal, TexCoords);
    vec3 N = normalize(nSample.rgb);
    float roughness = clamp(nSample.a, 0.04, 1.0);
    if (length(nSample.rgb) < 0.01 || roughness > 0.75) {
        FragColor = vec4(scene, 1.0);
        return;
    }

    vec3 fragPos = ReconstructViewPos(TexCoords, depth);
    float originZ = ViewZ(fragPos);
    // Skip reflectors sitting on near/far clip — unstable depth → banding
    if (NearFarFade(originZ) < 0.05) {
        FragColor = vec4(scene, 1.0);
        return;
    }

    vec3 V = normalize(-fragPos);
    float ndotv = max(dot(N, V), 0.0);
    if (ndotv <= 0.0) {
        FragColor = vec4(scene, 1.0);
        return;
    }

    vec3 R = normalize(reflect(-V, N));
    // Reflection pointing into the camera / behind near plane: abort early
    if (R.z > 0.85) { // strongly toward +Z (behind camera in RH view)
        FragColor = vec4(scene, 1.0);
        return;
    }

    float jitter = InterleavedGradientNoise(gl_FragCoord.xy);
    // Bias off the surface along normal AND a bit along reflection to avoid self-hit strips
    vec3 origin = fragPos + N * (0.04 + originZ * 0.001) + R * 0.02;

    vec2 hitUV;
    float conf;
    if (!TraceSSR(origin, R, jitter, hitUV, conf)) {
        FragColor = vec4(scene, 1.0);
        return;
    }

    vec3 hitColor = texture(sceneColor, hitUV).rgb;
    float gloss = pow(1.0 - roughness, 2.0);
    float fresnel = FresnelSchlick(ndotv, 0.04);
    float weight = intensity * gloss * mix(fresnel, 1.0, 0.35) * conf;

    FragColor = vec4(scene + hitColor * weight, 1.0);
}
