#version 330 core
// Pure unlit outline — ignores scene lights / material shading.
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;
layout (location = 2) out vec4 gNormal;

uniform vec3 outlineColor;

void main()
{
    FragColor = vec4(outlineColor, 1.0);
    BrightColor = vec4(0.0);
    gNormal = vec4(0.0);
}
