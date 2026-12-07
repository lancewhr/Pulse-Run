#version 330 core
in vec2 uv;
in vec4 tint;
out vec4 fragColor;
void main() {
    float r2 = dot(uv,uv);
    if (r2 > 1.0) discard;
    float glow = exp(-4.0 * r2) * (1.0 - smoothstep(0.65,1.0,r2));
    fragColor = vec4(tint.rgb, tint.a * glow);
}
