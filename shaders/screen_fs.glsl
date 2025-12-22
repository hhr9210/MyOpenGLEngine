#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D screenTexture;
uniform sampler2D bloomBlur;
uniform bool bloom;
uniform float bloomIntensity;
uniform float exposure;
uniform float gamma = 2.2;
uniform bool useFXAA;
uniform vec2 resolution;

vec3 GetSceneColor(vec2 uv) {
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
    vec3 rgbNW = GetSceneColor(fragCoord + (vec2(-1.0, -1.0) / resolution));
    vec3 rgbNE = GetSceneColor(fragCoord + (vec2(1.0, -1.0) / resolution));
    vec3 rgbSW = GetSceneColor(fragCoord + (vec2(-1.0, 1.0) / resolution));
    vec3 rgbSE = GetSceneColor(fragCoord + (vec2(1.0, 1.0) / resolution));
    vec3 rgbM  = GetSceneColor(fragCoord);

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
        GetSceneColor(fragCoord + dir * (1.0 / 3.0 - 0.5)) +
        GetSceneColor(fragCoord + dir * (2.0 / 3.0 - 0.5)));

    vec3 rgbB = rgbA * 0.5 + 0.25 * (
        GetSceneColor(fragCoord + dir * -0.5) +
        GetSceneColor(fragCoord + dir * 0.5));

    float lumaB = dot(rgbB, luma);

    if ((lumaB < lumaMin) || (lumaB > lumaMax)) {
        return rgbA;
    } else {
        return rgbB;
    }
}

void main()
{             
    if (useFXAA) {
        FragColor = vec4(applyFXAA(TexCoords, resolution), 1.0);
    } else {
        FragColor = vec4(GetSceneColor(TexCoords), 1.0);
    }
}
