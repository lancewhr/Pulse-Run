#version 330 core

in vec2 uv;
out vec4 fragColor;

uniform sampler2D sourceColor;
uniform vec2 direction;

void main() {
    vec2 stepUv = direction / vec2(textureSize(sourceColor, 0));
    vec2 nearOffset = 1.384615 * stepUv;
    vec2 farOffset = 3.230769 * stepUv;
    vec3 color = texture(sourceColor, uv).rgb * 0.227027;
    color += (texture(sourceColor, uv - nearOffset).rgb + texture(sourceColor, uv + nearOffset).rgb) * 0.316216;
    color += (texture(sourceColor, uv - farOffset).rgb + texture(sourceColor, uv + farOffset).rgb) * 0.070270;
    fragColor = vec4(color, 1.0);
}
