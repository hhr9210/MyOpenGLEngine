#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

out vec2 TexCoords;
out vec3 WorldPos;
out vec3 Normal;
out vec3 ViewNormal;

#include "ubo_blocks.glsl"
uniform mat4 model;

void main()
{
    TexCoords = aTexCoords;
    WorldPos = vec3(model * vec4(aPos, 1.0));
    mat3 normalMat = mat3(transpose(inverse(model)));
    Normal = normalMat * aNormal;
    ViewNormal = mat3(view) * Normal;
    gl_Position = projection * view * vec4(WorldPos, 1.0);
}
