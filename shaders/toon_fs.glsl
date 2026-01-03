#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

uniform vec3 lightPositions[4];
uniform vec3 lightColors[4];
uniform float lightRadii[4]; // Pass radii if available, or ignore for now

uniform vec3 dirLightDirection;
uniform vec3 dirLightColor;

uniform vec3 viewPos;
uniform vec3 albedo;

uniform float threshold;
uniform float specularSize; // 0.0 to 1.0 (small to large highlight)
uniform vec3 specularColor;
uniform float outlineWidth; // 0.0 to 1.0
uniform vec3 outlineColor;

uniform sampler2D albedoMap;
uniform bool useAlbedoMap;

// Post-processing bloom threshold (if reused from other shaders)
uniform float bloomThreshold;

void main()
{
    vec3 baseColor = albedo;
    if (useAlbedoMap) {
        baseColor *= texture(albedoMap, TexCoords).rgb;
    }

    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    // 1. Outline (Rim)
    // dot(N, V) is 0 at perpendicular (edge), 1 at center.
    // If dot < width, it's an outline.
    // outlineWidth should be small, e.g., 0.1
    if (dot(norm, viewDir) < outlineWidth) {
        FragColor = vec4(outlineColor, 1.0);
        return;
    }

    // 2. Lighting Calculation
    float totalDiffuse = 0.0;
    float totalSpecular = 0.0;

    // Directional Light
    vec3 lightDir = normalize(-dirLightDirection);
    float diff = max(dot(norm, lightDir), 0.0);
    totalDiffuse += diff;

    // Specular (Blinn-Phong)
    vec3 halfwayDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(norm, halfwayDir), 0.0), 32.0);
    totalSpecular += spec;

    // Point Lights
    for(int i = 0; i < 4; i++) {
        // Simple check if light exists (color not black)
        if(length(lightColors[i]) > 0.01) {
            vec3 lightDir = normalize(lightPositions[i] - FragPos);
            float distance = length(lightPositions[i] - FragPos);
            float attenuation = 1.0 / (1.0 + 0.09 * distance + 0.032 * distance * distance);
            
            // Diffuse
            float diff = max(dot(norm, lightDir), 0.0);
            totalDiffuse += diff * attenuation;

            // Specular
            vec3 halfwayDir = normalize(lightDir + viewDir);
            float spec = pow(max(dot(norm, halfwayDir), 0.0), 32.0);
            totalSpecular += spec * attenuation;
        }
    }

    // 3. Toon Quantization (Binary)
    // Diffuse: Dark or Bright
    // We use a smoothstep or hard step. User asked for Binary (2 parts).
    // ambient part (dark) vs lit part (bright).
    float lightIntensity = (totalDiffuse > threshold) ? 1.0 : 0.4; // 0.4 as shadow intensity

    // Specular: Binary
    // specularSize controls how easy it is to trigger specular.
    // Larger size -> Lower threshold.
    // Let's map size 0..1 to threshold 1..0 ? 
    // Or just compare raw spec value.
    // If size is "size of highlight", then larger size means lower cutoff.
    float specCutoff = 1.0 - specularSize;
    // Ensure we don't divide by zero or have weird ranges.
    // Typical spec value is 0..1.
    // If specularSize is 0.1 (small), we want spec > 0.9.
    // If specularSize is 0.9 (large), we want spec > 0.1.
    float specIntensity = (totalSpecular > (1.0 - specularSize)) ? 1.0 : 0.0;

    // Final Color Composition
    vec3 finalColor = baseColor * lightIntensity + specIntensity * specularColor;

    FragColor = vec4(finalColor, 1.0);
}
