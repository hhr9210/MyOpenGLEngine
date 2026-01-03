#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in vec3 aTangent;
layout (location = 4) in vec3 aBitangent;

out vec2 TexCoords;
out vec3 WorldPos;
out vec3 Normal;
out mat3 TBN;
out vec4 FragPosLightSpace;
out vec3 TangentViewPos;
out vec3 TangentFragPos;

uniform mat4 projection;
uniform mat4 view;
uniform mat4 model;
uniform mat4 lightSpaceMatrix;
uniform vec3 camPos;

void main()
{
    TexCoords = aTexCoords;
    WorldPos = vec3(model * vec4(aPos, 1.0));

    mat3 normalMatrix = transpose(inverse(mat3(model)));

    vec3 N = normalize(normalMatrix * aNormal);
    vec3 T = normalize(normalMatrix * aTangent);
    vec3 B_geo = normalize(normalMatrix * aBitangent);

    // Gram-Schmidt 正交化
    T = normalize(T - dot(T, N) * N);

    // 重新计算 B 并检查手性
    vec3 B = cross(N, T);
    if (dot(B, B_geo) < 0.0)
    {
        B = -B;
    }

    TBN = mat3(T, B, N);

    // world -> tangent
    mat3 TBN_trans = transpose(TBN);
    TangentViewPos = TBN_trans * camPos;
    TangentFragPos = TBN_trans * WorldPos;

    FragPosLightSpace = lightSpaceMatrix * vec4(WorldPos, 1.0);
    Normal = N;

    gl_Position = projection * view * vec4(WorldPos, 1.0);
}
