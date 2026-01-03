#version 330 core
layout (location = 0) out vec4 gPosition;
layout (location = 1) out vec4 gNormal;
layout (location = 2) out vec4 gAlbedo;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

uniform vec3 albedo;
uniform sampler2D albedoMap;
uniform bool useAlbedoMap;

void main()
{
    // Store the fragment position vector in the first gbuffer texture
    gPosition = vec4(FragPos, 1.0);
    // Also store the per-fragment normals into the gbuffer
    gNormal = vec4(normalize(Normal), 1.0);
    
    // Store albedo
    if (useAlbedoMap) {
        gAlbedo = texture(albedoMap, TexCoords);
    } else {
        gAlbedo = vec4(albedo, 1.0);
    }
}
