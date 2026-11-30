#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D sceneColor;
uniform sampler2D ssao;
uniform float strength;

void main()
{
    vec3 color = texture(sceneColor, TexCoords).rgb;
    float ao = texture(ssao, TexCoords).r;
    ao = mix(1.0, ao, clamp(strength, 0.0, 1.0));
    FragColor = vec4(color * ao, 1.0);
}
