#version 330 core
in vec3 vWorld;
out vec4 FragColor;

uniform vec3 camPos;
uniform float fadeStart;
uniform float fadeEnd;

// Anti-aliased 1px line mask using screen-space derivatives.
float LineMask(vec2 p, float scale) {
    vec2 c = p / scale;
    vec2 g = abs(fract(c - 0.5) - 0.5) / fwidth(c);
    return 1.0 - min(min(g.x, g.y), 1.0);
}

void main() {
    vec2 p = vWorld.xz;

    float minor = LineMask(p, 1.0);
    float major = LineMask(p, 10.0);

    vec3 color = mix(vec3(0.26), vec3(0.46), major);
    float alpha = max(minor * 0.55, major * 0.85);

    // World axes: line z=0 -> X axis (red), line x=0 -> Z axis (blue)
    float ax = 1.0 - smoothstep(0.0, 0.02, abs(p.y));
    float az = 1.0 - smoothstep(0.0, 0.02, abs(p.x));
    if (ax > 0.0) { color = mix(color, vec3(0.85, 0.28, 0.28), ax); alpha = max(alpha, ax); }
    if (az > 0.0) { color = mix(color, vec3(0.30, 0.50, 0.92), az); alpha = max(alpha, az); }

    float dist = length(vWorld - camPos);
    alpha *= 1.0 - smoothstep(fadeStart, fadeEnd, dist);

    if (alpha <= 0.002) discard;
    FragColor = vec4(color, alpha);
}
