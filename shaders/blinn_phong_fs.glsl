#version 330 core
layout (location = 0) out vec4 FragColor;
layout (location = 1) out vec4 BrightColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;
in vec4 FragPosLightSpace;

uniform vec3 lightPositions[4];
uniform vec3 lightColors[4];
uniform vec3 viewPos;
uniform vec3 objectColor;
uniform bool usePattern;
uniform sampler2D diffuseMap;
uniform sampler2D normalMap;
uniform bool useDiffuseMap;
uniform bool useNormalMap;

uniform sampler2D shadowMap;
uniform vec3 dirLightDirection;
uniform vec3 dirLightColor;
uniform float ambientIntensity;
uniform float bloomThreshold;
uniform samplerCube skybox;
uniform float shininess;

float ShadowCalculation(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir)
{
    // perform perspective divide
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    // transform to [0,1] range
    projCoords = projCoords * 0.5 + 0.5;
    // get closest depth value from light's perspective (using [0,1] range fragPosLight as coords)
    float closestDepth = texture(shadowMap, projCoords.xy).r; 
    // get depth of current fragment from light's perspective
    float currentDepth = projCoords.z;
    // check whether current frag pos is in shadow
    float bias = max(0.05 * (1.0 - dot(normal, lightDir)), 0.005);
    // PCF
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for(int x = -1; x <= 1; ++x)
    {
        for(int y = -1; y <= 1; ++y)
        {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r; 
            shadow += currentDepth - bias > pcfDepth  ? 1.0 : 0.0;        
        }    
    }
    shadow /= 9.0;
    
    // keep the shadow at 0.0 when outside the far_plane region of the light's frustum.
    if(projCoords.z > 1.0)
        shadow = 0.0;
        
    return shadow;
}

vec3 getNormalFromMap()
{
    vec3 tangentNormal = texture(normalMap, TexCoords).xyz * 2.0 - 1.0;

    vec3 Q1  = dFdx(FragPos);
    vec3 Q2  = dFdy(FragPos);
    vec2 st1 = dFdx(TexCoords);
    vec2 st2 = dFdy(TexCoords);

    vec3 N   = normalize(Normal);
    vec3 T  = normalize(Q1*st2.t - Q2*st1.t);
    vec3 B  = -normalize(cross(N, T));
    mat3 TBN = mat3(T, B, N);

    return normalize(TBN * tangentNormal);
}

void main() {
    vec3 finalColor = objectColor;
    if (useDiffuseMap) {
        finalColor = texture(diffuseMap, TexCoords).rgb;
    }

    if (usePattern && !useDiffuseMap) {
        float scale = 10.0; // 控制棋盘格密度
        float check = mod(floor(TexCoords.x * scale) + floor(TexCoords.y * scale), 2.0);
        // 如果是0则深色，1则浅色
        vec3 patternColor = (check == 0.0) ? vec3(0.2) : vec3(0.8); 
        finalColor = patternColor * objectColor; 
    }

    vec3 norm = normalize(Normal);
    if (useNormalMap) {
        norm = getNormalFromMap();
    }
    vec3 viewDir = normalize(viewPos - FragPos);

    // 1. Point Lights (Multiple)
    vec3 ambient = ambientIntensity * finalColor; 
    vec3 pointLightResult = vec3(0.0);

    for(int i = 0; i < 4; ++i)
    {
        // Skip black lights (unused)
        if(length(lightColors[i]) < 0.01) continue;

        vec3 lightDir = normalize(lightPositions[i] - FragPos);
        float diff = max(dot(norm, lightDir), 0.0);
        vec3 diffuse = diff * lightColors[i];
        vec3 halfwayDir = normalize(lightDir + viewDir);
        float spec = pow(max(dot(norm, halfwayDir), 0.0), shininess);
        vec3 specular = spec * lightColors[i];
        
        // Attenuation (Optional but good for point lights)
        float distance = length(lightPositions[i] - FragPos);
        float attenuation = 1.0 / (1.0 + 0.09 * distance + 0.032 * distance * distance);
        
        pointLightResult += (diffuse + specular) * finalColor * attenuation;
    }

    // 2. Directional Light (Sun - Shadowed)
    vec3 dirLightDir = normalize(-dirLightDirection);
    float diffDir = max(dot(norm, dirLightDir), 0.0);
    vec3 diffuseDir = diffDir * dirLightColor;
    vec3 halfwayDirDir = normalize(dirLightDir + viewDir);
    float specDir = pow(max(dot(norm, halfwayDirDir), 0.0), shininess);
    vec3 specularDir = specDir * dirLightColor;
    
    float shadow = ShadowCalculation(FragPosLightSpace, norm, dirLightDir);
    vec3 dirLightResult = (1.0 - shadow) * (diffuseDir + specularDir) * finalColor;

    vec3 result = ambient + pointLightResult + dirLightResult;

    // Reflection
    vec3 R = reflect(-viewDir, norm);
    // Use shininess to determine reflection sharpness (LOD)
    // Higher shininess -> Lower LOD (Sharp)
    // Map 2.0-256.0 to roughly 8.0-0.0
    float lod = max(0.0, 8.0 - log2(shininess)); 
    vec3 reflectionColor = textureLod(skybox, R, lod).rgb;
    
    // Mix reflection based on simplified Fresnel/Specular strength
    // Using a base reflectivity + fresnel
    float fresnel = pow(1.0 - max(dot(norm, viewDir), 0.0), 3.0);
    // Artificial mix factor based on shininess: shinier objects reflect more
    float reflectFactor = clamp(shininess / 128.0, 0.0, 1.0) * 0.5 + fresnel * 0.5;
    
    // Reduce reflection intensity to avoid washing out shadows
    reflectionColor *= 0.3;

    result = mix(result, reflectionColor, clamp(reflectFactor, 0.0, 0.8));

    FragColor = vec4(result, 1.0);

    // check whether result is higher than some threshold, if so, output as threshold color
    float brightness = dot(result, vec3(0.2126, 0.7152, 0.0722));
    if(brightness > bloomThreshold)
        BrightColor = vec4(result, 1.0);
    else
        BrightColor = vec4(0.0, 0.0, 0.0, 1.0);
}