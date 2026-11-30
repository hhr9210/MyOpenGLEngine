#version 330 core
out vec4 FragColor;
in vec2 TexCoords;

uniform sampler2D src;

// 4-tap box downsample (src is higher-res; viewport is half size)
void main()
{
    vec2 texel = 1.0 / vec2(textureSize(src, 0));
    vec3 c = texture(src, TexCoords + vec2(-0.5, -0.5) * texel).rgb;
    c += texture(src, TexCoords + vec2( 0.5, -0.5) * texel).rgb;
    c += texture(src, TexCoords + vec2(-0.5,  0.5) * texel).rgb;
    c += texture(src, TexCoords + vec2( 0.5,  0.5) * texel).rgb;
    FragColor = vec4(c * 0.25, 1.0);
}
