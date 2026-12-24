#version 460
layout(binding = 0) uniform sampler2D t;
layout(std140, binding = 0) uniform U { vec4 px; };
layout(location = 0) out vec4 o;
float L(vec2 u) { return dot(textureLod(t, u, 0.0).rgb, vec3(0.299, 0.587, 0.114)); }
void main() {
    vec2 u = gl_FragCoord.xy * px.xy, d = px.xy;
    vec4 c = textureLod(t, u, 0.0);
    float m = dot(c.rgb, vec3(0.299, 0.587, 0.114)), a = L(u + d * vec2(-.5)), b = L(u + d * vec2(.5, -.5)), e = L(u + d * vec2(-.5, .5)), f = L(u + d * .5);
    float lo = min(m, min(min(a, b), min(e, f))), hi = max(m, max(max(a, b), max(e, f)));
    if (hi - lo < max(0.04, hi * 0.125)) { o = c; return; }
    vec2 g = vec2(-((a + b) - (e + f)), (a + e) - (b + f));
    g = clamp(g / (min(abs(g.x), abs(g.y)) + max((a + b + e + f) * 0.03125, 0.0078125)), -8.0, 8.0) * d;
    vec3 p = 0.5 * (textureLod(t, u - g / 6.0, 0.0).rgb + textureLod(t, u + g / 6.0, 0.0).rgb);
    vec3 q = 0.5 * p + 0.25 * (textureLod(t, u - g * 0.5, 0.0).rgb + textureLod(t, u + g * 0.5, 0.0).rgb);
    float l = dot(q, vec3(0.299, 0.587, 0.114));
    o = vec4(l < lo || l > hi ? p : q, c.a);
}
