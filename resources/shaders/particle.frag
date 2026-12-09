#version 330 core
in vec2 uv;
in vec4 tint;
flat in float particleStyle;
out vec4 fragColor;
void main() {
    float r2 = dot(uv,uv);
    float footprint = max(fwidth(r2), 0.02);
    if (r2 > 1.0) discard;
    float glow = exp(-4.0 * r2) * (1.0 - smoothstep(0.65,1.0,r2));
    if (particleStyle > 0.5) {
        float edge = 1.0 - smoothstep(1.0 - footprint, 1.0, r2);
        glow = (exp(-5.0 * r2) * 0.55 + exp(-1.7 * r2) * 0.45) * edge;
    }
    fragColor = vec4(tint.rgb, tint.a * glow);
}
