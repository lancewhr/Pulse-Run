#version 330 core
layout(location=0) in vec2 corner;
layout(location=1) in vec3 center;
layout(location=2) in vec4 color;
layout(location=3) in float size;
layout(location=4) in float style;
uniform mat4 view;
uniform mat4 projection;
out vec2 uv;
out vec4 tint;
flat out float particleStyle;
void main() {
    vec4 eye = view * vec4(center, 1.0);
    eye.xy += corner * size;
    gl_Position = projection * eye;
    uv = corner;
    tint = color;
    particleStyle = style;
}
