#version 330 core
out float FragColor;

in vec2 TexCoords;

uniform sampler2D gDepth;
uniform sampler2D gNormal;
uniform sampler2D texNoise;

uniform vec3 samples[64];
uniform mat4 projection;
uniform mat4 invProjection;
uniform vec2 noiseScale;
uniform float radius;
uniform float bias;
uniform int kernelSize;

vec3 ReconstructViewPos(vec2 uv, float depth)
{
    vec4 clip = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 view = invProjection * clip;
    return view.xyz / view.w;
}

void main()
{
    float depth = texture(gDepth, TexCoords).r;
    // Far plane / empty: no occlusion
    if (depth > 0.999)
    {
        FragColor = 1.0;
        return;
    }

    vec3 fragPos = ReconstructViewPos(TexCoords, depth);
    vec3 normal = normalize(texture(gNormal, TexCoords).rgb);
    if (length(normal) < 0.01)
    {
        FragColor = 1.0;
        return;
    }

    vec3 randomVec = normalize(texture(texNoise, TexCoords * noiseScale).xyz);

    vec3 tangent = normalize(randomVec - normal * dot(randomVec, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN = mat3(tangent, bitangent, normal);

    float occlusion = 0.0;
    int count = clamp(kernelSize, 1, 64);
    for (int i = 0; i < count; ++i)
    {
        vec3 samplePos = fragPos + TBN * samples[i] * radius;
        vec4 offset = projection * vec4(samplePos, 1.0);
        offset.xyz /= offset.w;
        offset.xyz = offset.xyz * 0.5 + 0.5;

        if (offset.x < 0.0 || offset.x > 1.0 || offset.y < 0.0 || offset.y > 1.0)
            continue;

        float sampleDepth = texture(gDepth, offset.xy).r;
        vec3 sampleView = ReconstructViewPos(offset.xy, sampleDepth);

        float rangeCheck = smoothstep(0.0, 1.0, radius / abs(fragPos.z - sampleView.z));
        occlusion += (sampleView.z >= samplePos.z + bias ? 1.0 : 0.0) * rangeCheck;
    }

    occlusion = 1.0 - (occlusion / float(count));
    FragColor = occlusion;
}
