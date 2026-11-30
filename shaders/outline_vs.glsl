#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

#include "ubo_blocks.glsl"
uniform mat4 model;
uniform float outlineWidth;

void main()
{
    mat4 mv = view * model;
    vec4 clipPos = projection * mv * vec4(aPos, 1.0);

    mat3 normalMat = mat3(transpose(inverse(mv)));
    vec3 viewNormal = normalize(normalMat * aNormal);
    vec4 clipNormal = projection * vec4(viewNormal, 0.0);

    vec2 n2 = clipNormal.xy;
    float len = length(n2);
    if (len > 1e-5)
        clipPos.xy += (n2 / len) * outlineWidth * clipPos.w;

    gl_Position = clipPos;
}
