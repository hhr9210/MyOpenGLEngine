#version 330 core
out vec4 FragColor;
in vec2 TexCoords;

uniform sampler2D mip0;
uniform sampler2D mip1;
uniform sampler2D mip2;
uniform sampler2D mip3;
uniform sampler2D mip4;
uniform int mipCount;

// Conservative weights so the pyramid does not wash out the scene.
uniform float weight0 = 0.40;
uniform float weight1 = 0.28;
uniform float weight2 = 0.18;
uniform float weight3 = 0.10;
uniform float weight4 = 0.04;

void main()
{
    vec3 c = texture(mip0, TexCoords).rgb * weight0;
    if (mipCount > 1) c += texture(mip1, TexCoords).rgb * weight1;
    if (mipCount > 2) c += texture(mip2, TexCoords).rgb * weight2;
    if (mipCount > 3) c += texture(mip3, TexCoords).rgb * weight3;
    if (mipCount > 4) c += texture(mip4, TexCoords).rgb * weight4;
    FragColor = vec4(c, 1.0);
}
