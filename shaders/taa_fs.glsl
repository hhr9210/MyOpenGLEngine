#version 330 core
// Temporal AA resolve on LDR: reproject history via depth, neighborhood-clamp, blend.
out vec4 FragColor;
in vec2 TexCoords;

uniform sampler2D currentColor;
uniform sampler2D historyColor;
uniform sampler2D gDepth;
uniform mat4 invViewProj;      // current (jittered) clip → world
uniform mat4 prevViewProj;     // previous (jittered) world → clip
uniform vec2 texelSize;
uniform float feedback;        // history weight, e.g. 0.9
uniform bool historyValid;

float Luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

vec3 RGBToYCoCg(vec3 c) {
    return vec3(
        0.25 * c.r + 0.5 * c.g + 0.25 * c.b,
        0.5 * c.r - 0.5 * c.b,
       -0.25 * c.r + 0.5 * c.g - 0.25 * c.b);
}

vec3 YCoCgToRGB(vec3 c) {
    return vec3(
        c.x + c.y - c.z,
        c.x + c.z,
        c.x - c.y - c.z);
}

void main() {
    vec2 uv = TexCoords;
    vec3 current = texture(currentColor, uv).rgb;

    if (!historyValid) {
        FragColor = vec4(current, 1.0);
        return;
    }

    float depth = texture(gDepth, uv).r;
    // Sky / empty: no reliable reprojection
    if (depth >= 0.9999) {
        FragColor = vec4(current, 1.0);
        return;
    }

    vec4 clip = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 worldH = invViewProj * clip;
    vec3 world = worldH.xyz / max(worldH.w, 1e-6);

    vec4 prevClip = prevViewProj * vec4(world, 1.0);
    vec2 prevUv = (prevClip.xy / max(prevClip.w, 1e-6)) * 0.5 + 0.5;

    bool outOfBounds = prevUv.x < 0.0 || prevUv.x > 1.0 || prevUv.y < 0.0 || prevUv.y > 1.0
                    || prevClip.w <= 0.0;
    if (outOfBounds) {
        FragColor = vec4(current, 1.0);
        return;
    }

    // 3x3 neighborhood min/max in YCoCg for ghosting control
    vec3 cY = RGBToYCoCg(current);
    vec3 nMin = cY;
    vec3 nMax = cY;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            if (x == 0 && y == 0) continue;
            vec3 s = RGBToYCoCg(texture(currentColor, uv + vec2(float(x), float(y)) * texelSize).rgb);
            nMin = min(nMin, s);
            nMax = max(nMax, s);
        }
    }

    vec3 history = texture(historyColor, prevUv).rgb;
    vec3 hY = clamp(RGBToYCoCg(history), nMin, nMax);
    history = YCoCgToRGB(hY);

    // Slightly favor current on high luma delta (disocclusion / lighting pop)
    float lumDelta = abs(Luma(current) - Luma(history));
    float adapt = clamp(lumDelta * 4.0, 0.0, 1.0);
    float w = mix(feedback, min(feedback, 0.6), adapt);

    vec3 result = mix(current, history, w);
    FragColor = vec4(result, 1.0);
}
