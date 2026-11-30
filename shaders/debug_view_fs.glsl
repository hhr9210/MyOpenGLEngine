#version 330 core
in vec2 TexCoords;
out vec4 FragColor;

uniform int mode; // 1 normals, 2 depth, 3 SSAO, 4 HDR colour
uniform sampler2D texColor;
uniform sampler2D texNormal;
uniform sampler2D texDepth;
uniform sampler2D texAO;
uniform float nearPlane;
uniform float farPlane;

void main() {
    vec2 uv = TexCoords;

    if (mode == 1) {
        vec3 n = texture(texNormal, uv).rgb;
        FragColor = vec4(n * 0.5 + 0.5, 1.0);
    } else if (mode == 2) {
        float z = texture(texDepth, uv).r;
        float ndc = z * 2.0 - 1.0;
        float lin = (2.0 * nearPlane * farPlane) /
                    (farPlane + nearPlane - ndc * (farPlane - nearPlane));
        FragColor = vec4(vec3(1.0 - clamp(lin / farPlane, 0.0, 1.0)), 1.0);
    } else if (mode == 3) {
        float ao = texture(texAO, uv).r;
        FragColor = vec4(vec3(ao), 1.0);
    } else {
        vec3 c = texture(texColor, uv).rgb;
        c = c / (c + vec3(1.0)); // Reinhard preview of HDR
        FragColor = vec4(c, 1.0);
    }
}
