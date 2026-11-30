#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D screenTexture;
uniform sampler2D bloomBlur;
uniform bool bloom;
uniform float bloomIntensity;
uniform float exposure;
uniform float gamma = 2.2;
uniform bool useACES;

// Narkowicz 2015 — fitted ACES filmic curve
vec3 ACESFilm(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main()
{
    vec3 hdrColor = texture(screenTexture, TexCoords).rgb;
    vec3 bloomColor = texture(bloomBlur, TexCoords).rgb;

    if (bloom)
        hdrColor += bloomColor * bloomIntensity;

    hdrColor *= exposure;

    vec3 result;
    if (useACES) {
        result = ACESFilm(hdrColor);
    } else {
        result = vec3(1.0) - exp(-hdrColor);
    }
    result = pow(result, vec3(1.0 / gamma));
    FragColor = vec4(result, 1.0);
}
