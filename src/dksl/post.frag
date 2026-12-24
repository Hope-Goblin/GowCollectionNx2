#version 460
// final pass: picture area of the game's target to a rectangle of the screen; sharpening, gamma, saturation, dither
layout(binding = 0) uniform sampler2D t;
layout(std140, binding = 0) uniform U { vec4 r, a, b, c; }; // r: x,y,1/w,1/h  a: uv origin, uv size  b: exact, sharp, gamma, saturation  c: vibrance, dither
layout(location = 0) out vec4 o;
void main() {
    vec2 u = a.xy + (gl_FragCoord.xy - r.xy) * r.zw * a.zw;
    vec3 e = textureLod(t, u, 0.0).rgb;
    if (b.y > 0.0) {
        vec2 d = 1.0 / vec2(textureSize(t, 0));
        vec3 n = textureLod(t, u - vec2(0, d.y), 0.0).rgb, s = textureLod(t, u + vec2(0, d.y), 0.0).rgb;
        vec3 w = textureLod(t, u - vec2(d.x, 0), 0.0).rgb, x = textureLod(t, u + vec2(d.x, 0), 0.0).rgb;
        vec3 lo = min(min(n, s), min(w, x)), hi = max(max(n, s), max(w, x));
        vec3 l = -min(lo / max(4.0 * hi, 1e-4), (1.0 - hi) / max(4.0 - 4.0 * lo, 1e-4));
        float k = max(-0.1875, min(max(l.r, max(l.g, l.b)), 0.0)) * b.y;
        e = clamp((e + k * (n + s + w + x)) / (1.0 + 4.0 * k), 0.0, 1.0);
    }
    if (b.w != 1.0 || c.x != 0.0) {
        float g = dot(e, vec3(0.2126, 0.7152, 0.0722)), v = max(e.r, max(e.g, e.b)) - min(e.r, min(e.g, e.b));
        e = clamp(mix(vec3(g), e, b.w + c.x * (1.0 - v)), 0.0, 1.0);
    }
    if (b.z != 1.0) e = pow(e, vec3(b.z));
    if (c.y > 0.0) e += (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
    o = vec4(e, 1.0);
}
