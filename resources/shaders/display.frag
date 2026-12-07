#version 330 core

in vec2 uv;
out vec4 fragColor;

uniform sampler2D sceneColor;
uniform sampler2D bloomColor;
uniform bool bloomEnabled;
uniform bool toneMapping;
uniform float exposure;

vec3 encodeSrgb(vec3 linearColor) {
    return mix(1.055 * pow(linearColor, vec3(1.0 / 2.4)) - 0.055,
               12.92 * linearColor, lessThanEqual(linearColor, vec3(0.0031308)));
}

void main() {
    vec3 hdrColor = max(texture(sceneColor, uv).rgb, vec3(0.0));
    if (bloomEnabled) {
        hdrColor += texture(bloomColor, uv).rgb * 0.32;
    }
    vec3 displayColor = clamp(hdrColor, 0.0, 1.0);
    if (toneMapping) {
        displayColor = exposure > 0.0 ? 1.0 - exp(-hdrColor * exposure) : vec3(0.0);
    }
    fragColor = vec4(encodeSrgb(displayColor), 1.0);
}
