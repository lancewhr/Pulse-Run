#version 330 core

in vec2 uv;
out vec4 fragColor;

uniform sampler2D sourceColor;

vec3 brightColor(vec2 sampleUv) {
    vec3 color = max(texture(sourceColor, sampleUv).rgb, vec3(0.0));
    float peak = max(max(color.r, color.g), color.b);
    return color * smoothstep(0.65, 1.25, peak);
}

void main() {
    vec2 texel = 1.0 / vec2(textureSize(sourceColor, 0));
    vec3 color = brightColor(uv + texel * vec2(-1.0, -1.0))
               + brightColor(uv + texel * vec2(1.0, -1.0))
               + brightColor(uv + texel * vec2(-1.0, 1.0))
               + brightColor(uv + texel * vec2(1.0, 1.0));
    fragColor = vec4(color * 0.25, 1.0);
}
