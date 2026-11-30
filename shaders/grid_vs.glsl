#version 330 core
layout(location = 0) in vec2 aPos; // xz plane

uniform mat4 viewProj;

out vec3 vWorld;

void main() {
    vWorld = vec3(aPos.x, 0.0, aPos.y);
    gl_Position = viewProj * vec4(vWorld, 1.0);
}
