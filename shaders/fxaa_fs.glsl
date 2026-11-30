#version 330 core
// FXAA on LDR (post-tonemap). Edge detect + blend in gamma space.
out vec4 FragColor;
in vec2 TexCoords;

uniform sampler2D inputTexture;
uniform vec2 inverseScreenSize; // 1/width, 1/height

#define FXAA_SPAN_MAX   8.0
#define FXAA_REDUCE_MUL (1.0 / 8.0)
#define FXAA_REDUCE_MIN (1.0 / 128.0)
#define FXAA_SUBPIX_TRIM  (1.0 / 4.0)
#define FXAA_SUBPIX_CAP   (3.0 / 4.0)

float Luma(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main() {
    vec2 uv = TexCoords;
    vec2 rcp = inverseScreenSize;

    vec3 rgbM  = texture(inputTexture, uv).rgb;
    vec3 rgbNW = texture(inputTexture, uv + vec2(-1.0, -1.0) * rcp).rgb;
    vec3 rgbNE = texture(inputTexture, uv + vec2( 1.0, -1.0) * rcp).rgb;
    vec3 rgbSW = texture(inputTexture, uv + vec2(-1.0,  1.0) * rcp).rgb;
    vec3 rgbSE = texture(inputTexture, uv + vec2( 1.0,  1.0) * rcp).rgb;

    float lumaM  = Luma(rgbM);
    float lumaNW = Luma(rgbNW);
    float lumaNE = Luma(rgbNE);
    float lumaSW = Luma(rgbSW);
    float lumaSE = Luma(rgbSE);

    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
    float lumaRange = lumaMax - lumaMin;

    // Early out on flat regions (keeps sharpness)
    if (lumaRange < max(0.0312, lumaMax * 0.125)) {
        FragColor = vec4(rgbM, 1.0);
        return;
    }

    vec2 dir;
    dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
    dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * (0.25 * FXAA_REDUCE_MUL), FXAA_REDUCE_MIN);
    float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
    dir = clamp(dir * rcpDirMin, vec2(-FXAA_SPAN_MAX), vec2(FXAA_SPAN_MAX)) * rcp;

    vec3 rgbA = 0.5 * (
        texture(inputTexture, uv + dir * (1.0 / 3.0 - 0.5)).rgb +
        texture(inputTexture, uv + dir * (2.0 / 3.0 - 0.5)).rgb);

    vec3 rgbB = rgbA * 0.5 + 0.25 * (
        texture(inputTexture, uv + dir * -0.5).rgb +
        texture(inputTexture, uv + dir *  0.5).rgb);

    float lumaB = Luma(rgbB);
    vec3 result = ((lumaB < lumaMin) || (lumaB > lumaMax)) ? rgbA : rgbB;

    // Mild subpixel blend toward local average (reduces shimmer)
    float lumaAvg = (lumaNW + lumaNE + lumaSW + lumaSE) * 0.25;
    float subpix = clamp((abs(lumaAvg - lumaM) / lumaRange - FXAA_SUBPIX_TRIM) *
                         (1.0 / (1.0 - FXAA_SUBPIX_TRIM)), 0.0, FXAA_SUBPIX_CAP);
    result = mix(result, (rgbNW + rgbNE + rgbSW + rgbSE) * 0.25, subpix * 0.5);

    FragColor = vec4(result, 1.0);
}
