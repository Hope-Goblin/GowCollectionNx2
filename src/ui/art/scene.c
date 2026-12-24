// scene.c: the two pictures behind the start screens, drawn from nothing but formulas (signed distances and noise).
// usage: scene <1|2> <state 0|1> <width> <height> <samples per side> <out.ppm>
//   1: a temple on a sea cliff in a storm (state 1: the moment of the lightning)
//   2: broken columns and floating rocks over the clouds, with the threads of the Fates (state 1: the threads alight)
// gcc -O3 -march=native -ffast-math -fopenmp scene.c -lm -o scene
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { float x, y, z; } V;
static inline V v(float x, float y, float z) { return (V){x, y, z}; }
static inline V add(V a, V b) { return v(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V sub(V a, V b) { return v(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V mul(V a, float s) { return v(a.x * s, a.y * s, a.z * s); }
static inline V had(V a, V b) { return v(a.x * b.x, a.y * b.y, a.z * b.z); }
static inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V cross(V a, V b) { return v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float len(V a) { return sqrtf(dot(a, a)); }
static inline V norm(V a) { return mul(a, 1.f / (len(a) + 1e-9f)); }
static inline float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
static inline V lerp3(V a, V b, float t) { return add(mul(a, 1 - t), mul(b, t)); }
static inline float ss(float a, float b, float x) { const float t = cl((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static inline float smin(float a, float b, float k) { const float h = cl(0.5f + 0.5f * (b - a) / k, 0, 1); return lerp(b, a, h) - k * h * (1 - h); }
static inline float maxf(float a, float b) { return a > b ? a : b; }
static inline float minf(float a, float b) { return a < b ? a : b; }

static inline uint32_t h3(int x, int y, int z) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static inline float r3(int x, int y, int z) { return (float)(h3(x, y, z) & 0xffffff) / 16777215.f; }
static float noise(V p) {
    const float fx = floorf(p.x), fy = floorf(p.y), fz = floorf(p.z);
    const int x = (int)fx, y = (int)fy, z = (int)fz;
    float a = p.x - fx, b = p.y - fy, c = p.z - fz;
    a = a * a * a * (a * (a * 6 - 15) + 10), b = b * b * b * (b * (b * 6 - 15) + 10), c = c * c * c * (c * (c * 6 - 15) + 10);
    return lerp(lerp(lerp(r3(x, y, z), r3(x + 1, y, z), a), lerp(r3(x, y + 1, z), r3(x + 1, y + 1, z), a), b),
                lerp(lerp(r3(x, y, z + 1), r3(x + 1, y, z + 1), a), lerp(r3(x, y + 1, z + 1), r3(x + 1, y + 1, z + 1), a), b), c);
}
static float fbm(V p, int n) {
    float s = 0, a = 0.5f;
    for (int i = 0; i < n; i++, a *= 0.5f) {
        s += a * noise(p);
        p = v(1.6f * p.x + 1.2f * p.y + 3.1f, -1.2f * p.x + 1.6f * p.y + 7.7f, 2.03f * p.z + 1.3f);
    }
    return s;
}
static float ridged(V p, int n) {
    float s = 0, a = 0.5f, k = 1;
    for (int i = 0; i < n; i++, a *= 0.5f) {
        const float r = 1 - fabsf(2 * noise(p) - 1);
        s += a * r * r * k, k = r;
        p = v(1.6f * p.x + 1.2f * p.y + 3.1f, -1.2f * p.x + 1.6f * p.y + 7.7f, 2.03f * p.z + 1.3f);
    }
    return s;
}
static inline float box(V p, V b) {
    const V q = v(fabsf(p.x) - b.x, fabsf(p.y) - b.y, fabsf(p.z) - b.z);
    return len(v(maxf(q.x, 0), maxf(q.y, 0), maxf(q.z, 0))) + minf(maxf(q.x, maxf(q.y, q.z)), 0);
}
// a fluted Doric column of height h standing at the origin; r at the foot. `cut`: the broken top's height (> h: whole)
static float column(V p, float h, float r, float cut, int seed) {
    const float t = cl(p.y / h, 0, 1), rr = r * (1 - 0.18f * t + 0.03f * sinf(t * 3.14f)), d2 = sqrtf(p.x * p.x + p.z * p.z);
    if (d2 > 2.2f * r || p.y > h + 2 * r || p.y < -r) return maxf(d2 - 1.6f * r, maxf(p.y - h - r, -p.y)); // far: a simple bound
    const float a = atan2f(p.z, p.x), fl = 0.045f * r * fabsf(sinf(a * 10));
    float shaft = maxf(d2 - rr + fl, fabsf(p.y - h * 0.5f) - h * 0.5f);
    const float drum = fabsf(fmodf(p.y + 100 * r, 1.9f * r) - 0.95f * r); // the joints between the drums
    shaft += 0.02f * r * ss(0.07f * r, 0.0f, drum);
    const float ech = maxf(d2 - lerp(rr, 1.32f * r, ss(h - 0.55f * r, h, p.y)), fabsf(p.y - h + 0.28f * r) - 0.28f * r);
    const float aba = box(sub(p, v(0, h + 0.16f * r, 0)), v(1.38f * r, 0.17f * r, 1.38f * r));
    float d = minf(shaft, minf(ech, aba));
    if (cut < h) {
        const float n = cut + 0.9f * r * (noise(v(p.x / r * 1.7f + seed, 3.f, p.z / r * 1.7f)) - 0.5f) + 0.6f * p.x;
        d = maxf(d, (p.y - n) * 0.7f);
    }
    return d;
}
typedef struct { float d; int m; } Hit; // m: 0 rock, 1 marble, 2 sea/none, 3 warm light

// ---------------------------------------------------------------------------------------------- 1: the temple in the storm
static float cliff(V p, int detail) {
    // a promontory: a tall sharp stack under the temple, broken shoulders and teeth of rock running down to the sea
    const V c = v(p.x - 12.2f, p.y, p.z - 3.4f);
    const float rad = sqrtf(c.x * c.x * 0.80f + c.z * c.z * 1.25f);
    if (rad > 34 || p.y > 13) return maxf(p.y - 12.2f, (rad - 32) * 0.6f);
    const float wob = 3.4f * (fbm(v(p.x * 0.16f, p.y * 0.045f, p.z * 0.16f), 3) - 0.45f);
    // how far the rock reaches at this height: steep above, spreading below
    const float h = cl((p.y + 2.f) / 13.2f, 0, 1.2f);
    const float reach = 7.15f + 7.4f * powf(1 - minf(h, 1), 1.9f) + 1.1f * sinf(h * 9.f + 0.5f * wob);
    float d = maxf((rad + wob - reach) * 0.62f, p.y - 11.1f - 0.30f * wob * ss(5.0f, 8.0f, rad));
    if (d > 4.5f) return d - 2.4f;
    if (detail) {
        const float k = ss(11.15f, 9.2f, p.y);
        const V w = v(p.x * 0.24f + 0.05f * p.y, p.y * 0.060f, p.z * 0.24f);
        d -= lerp(2.9f, 1.55f, ss(4.0f, 8.5f, p.y)) * (ridged(w, detail) - 0.45f) * k;                                          // buttresses and clefts
        if (detail > 3) d -= 0.75f * (ridged(v(p.x * 0.55f, p.y * 0.75f + 0.12f * p.x, p.z * 0.55f), detail - 1) - 0.4f) * k; // broken beds
    }
    // rocks in the water: broken ridges, lower the farther out
    const float rg = ridged(v(p.x * 0.30f + 0.22f * p.z + 4, 0.10f * p.y, p.z * 0.30f - 0.1f * p.x), 5);
    float low = p.y - (5.0f * powf(rg, 1.8f) * (0.25f + 1.0f * noise(v(p.x * 0.12f, 9, p.z * 0.12f))) - 1.75f + 2.6f * ss(15.5f, 9.5f, rad)) * ss(21, 13, rad) + 2.2f * ss(14, 20, rad);
    if (detail > 3) low -= 0.55f * (ridged(v(p.x * 0.8f, p.y * 0.55f, p.z * 0.8f), detail - 1) - 0.4f);
    return smin(d, low * 0.5f, 0.35f) * 0.55f;
}
static float temple(V p) {
    // front to the camera's left: 6 columns by 11; the last ones of the far end fallen
    const float ca = cosf(0.62f), sa = sinf(0.62f);
    p = sub(p, v(11.4f, 10.92f, 3.0f));
    p = v(ca * p.x + sa * p.z, p.y, -sa * p.x + ca * p.z);
    const float bound = box(sub(p, v(0, 2.6f, 0)), v(6.4f, 3.7f, 3.5f));
    if (bound > 1.5f) return bound;
    float d = 1e9f;
    for (int i = 0; i < 3; i++) d = minf(d, box(sub(p, v(0, -0.14f + 0.2f * i, 0)), v(6.0f - 0.24f * i, 0.13f, 3.05f - 0.24f * i)) - 0.015f);
    const float sx = 1.02f, sz = 0.98f, base = 0.40f, h = 3.0f, r = 0.29f;
    for (int side = 0; side < 2; side++) { // the long sides
        const float z = side ? 2.45f : -2.45f;
        const int i = (int)cl(roundf((p.x + 5.1f) / sx), 0, 10);
        for (int k = i > 0 ? i - 1 : 0; k <= (i < 10 ? i + 1 : 10); k++) {
            const float cut = k > 7 ? (side ? 1.4f + 1.1f * r3(k, side, 5) : 0.7f + 1.6f * r3(k, side, 5)) : 99;
            d = minf(d, column(sub(p, v(-5.1f + sx * k, base, z)), h, r, cut, k * 7 + side));
        }
    }
    const int j = (int)cl(roundf((p.z + 2.45f) / sz), 0, 5);
    for (int k = j > 0 ? j - 1 : 0; k <= (j < 5 ? j + 1 : 5); k++) d = minf(d, column(sub(p, v(-5.1f, base, -2.45f + sz * k)), h, r, 99, k));
    // the room inside, its architrave, frieze and gable; the far end broken off
    const float brk = p.x - 2.2f + 0.8f * (noise(v(p.y * 1.3f, p.z * 1.3f, 4)) - 0.5f) + 0.35f * (p.y - 3.4f);
    float cella = maxf(box(sub(p, v(-0.4f, base + 1.5f, 0)), v(3.2f, 1.55f, 1.45f)), -box(sub(p, v(-3.6f, base + 1.1f, 0)), v(1.2f, 1.12f, 0.62f)));
    cella = maxf(cella, -box(sub(p, v(-0.4f, base + 1.5f, 0)), v(3.0f, 1.45f, 1.25f)));
    d = minf(d, maxf(cella, brk - 0.6f));
    float arch = box(sub(p, v(0, base + h + 0.48f, 0)), v(5.45f, 0.18f, 2.8f));
    float frieze = box(sub(p, v(0, base + h + 0.86f, 0)), v(5.38f, 0.19f, 2.73f));
    const float tri = fabsf(fmodf(p.x + 50.f, 0.51f) - 0.255f), triz = fabsf(fmodf(p.z + 50.f, 0.49f) - 0.245f);
    frieze += 0.035f * ss(0.09f, 0.12f, fabsf(p.x) > 5.3f ? triz : tri);
    const float cor = box(sub(p, v(0, base + h + 1.12f, 0)), v(5.7f, 0.07f, 3.05f));
    const float y0 = base + h + 1.18f, slope = 0.36f;
    float gable = maxf(maxf((p.y - y0) + slope * fabsf(p.z) - slope * 3.05f, y0 - p.y) * 0.94f, fabsf(p.x) - 5.6f);
    gable = maxf(gable, -maxf(maxf((p.y - y0 - 0.12f) + slope * fabsf(p.z) - slope * 2.55f, y0 + 0.10f - p.y) * 0.94f, fabsf(p.x + 5.6f) - 0.16f));
    float up = minf(minf(arch, frieze), minf(cor, gable));
    d = minf(d, maxf(up, brk));
    // fallen drums and blocks
    d = minf(d, box(sub(p, v(4.2f, 0.62f, 0.5f)), v(0.55f, 0.24f, 0.30f)) - 0.02f);
    d = minf(d, box(sub(p, v(3.3f, 0.60f, -0.9f)), v(0.35f, 0.22f, 0.5f)) - 0.02f);
    return d - 0.02f * (noise(mul(p, 5.f)) - 0.4f);
}
static float sea_h(V p, int n) {
    float s = 0, a = 0.46f, f = 0.24f;
    V q = v(p.x, 0, p.z);
    for (int i = 0; i < n; i++) {
        const float w = 1 - fabsf(2 * noise(v(q.x * f + 13.f * i, i * 1.7f, q.z * f * 1.5f)) - 1);
        s += a * w * w, a *= 0.52f, f *= 1.93f;
        q = v(0.83f * q.x + 0.55f * q.z, 0, -0.55f * q.x + 0.83f * q.z);
    }
    return s - 0.35f;
}
static Hit map1(V p, int detail) {
    const float ca = cosf(0.62f), sa = sinf(0.62f);
    const V q = sub(p, v(11.4f, 9.35f, 3.0f)), l = v(ca * q.x + sa * q.z, q.y, -sa * q.x + ca * q.z);
    float bed = box(l, v(6.05f, 1.35f, 3.1f)) - 0.12f; // the bed of rock its steps are cut in
    if (bed < 1.5f) bed = (bed - 0.55f * (ridged(v(p.x * 0.55f, p.y * 0.5f, p.z * 0.55f), 4) - 0.55f) * ss(1.45f, 0.6f, l.y)) * 0.7f;
    const float c = smin(cliff(p, detail), bed, 0.7f), t = temple(p);
    Hit h = t < c ? (Hit){t, 1} : (Hit){c, 0};
    return h;
}
static const V kGlow1 = {0.62f, 0.10f, 0.78f};  // where the last light of the day comes from
static const V kBolt = {0.10f, 0.34f, 0.93f};   // the lightning's side of the sky
static float bolt_line(float x, float y, float *w) { // distance to the bolt in the picture's plane, in its own widths
    static float pt[5][129][2];
    static int ready;
#pragma omp critical
    if (!ready) {
        static const float e[5][4] = {{0.452f, 1.02f, 0.405f, 0.30f}, {0.452f, 0.78f, 0.330f, 0.44f}, {0.430f, 0.60f, 0.462f, 0.47f}, {0.455f, 0.90f, 0.372f, 0.70f}, {0.372f, 0.60f, 0.345f, 0.31f}};
        for (int b = 0; b < 5; b++) {
            pt[b][0][0] = e[b][0], pt[b][0][1] = e[b][1], pt[b][128][0] = e[b][2], pt[b][128][1] = e[b][3];
            for (int st = 128; st > 1; st /= 2) // halved again and again, each half pushed aside
                for (int i = 0; i < 128; i += st) {
                    const float dx = pt[b][i + st][0] - pt[b][i][0], dy = pt[b][i + st][1] - pt[b][i][1], k = 0.34f * (2 * r3(i + st / 2, b, 78) - 1);
                    pt[b][i + st / 2][0] = 0.5f * (pt[b][i][0] + pt[b][i + st][0]) - k * dy * 0.5625f, pt[b][i + st / 2][1] = 0.5f * (pt[b][i][1] + pt[b][i + st][1]) + k * dx;
                }
        }
        ready = 1;
    }
    float best = 9;
    static const float size[5] = {1, 0.42f, 0.36f, 0.30f, 0.22f};
    for (int b = 0; b < 5; b++)
        for (int i = 0; i < 128; i++) {
            const float *p = pt[b][i], *q = pt[b][i + 1], ex = (q[0] - p[0]) * 1.7778f, ey = q[1] - p[1], qx = (x - p[0]) * 1.7778f, qy = y - p[1];
            const float u = cl((qx * ex + qy * ey) / (ex * ex + ey * ey + 1e-12f), 0, 1), dx = qx - u * ex, dy = qy - u * ey;
            const float d = sqrtf(dx * dx + dy * dy) / (size[b] * (1 - 0.6f * i / 128.f));
            if (d < best) best = d;
        }
    return *w = best;
}
static V sky1(V rd, float state, float sx, float sy) {
    const float up = maxf(rd.y, 0.015f);
    const V q = v(rd.x / (up + 0.16f) * 0.9f, 0, rd.z / (up + 0.16f) * 0.9f);
    const float w1 = fbm(v(q.x * 0.55f + 2, 1.0f, q.z * 0.55f), 4), w2 = fbm(v(q.x * 0.55f + 9, 5.0f, q.z * 0.55f + 4), 4);
    const V c = v(q.x * 0.62f + 1.9f * w1, 3.3f, q.z * 0.62f + 1.9f * w2);
    const float n = 0.72f * fbm(c, 7) + 0.42f * ridged(v(c.x * 0.8f + 5, 2, c.z * 0.8f), 5) - 0.04f, n2 = 0.72f * fbm(add(c, v(0.10f, 0, 0.17f)), 6) + 0.42f * ridged(v(c.x * 0.8f + 5.08f, 2, c.z * 0.8f + 0.14f), 5) - 0.04f;
    const float thick = ss(0.30f, 0.72f, n), light = cl(0.5f + (n - n2) * 4.2f, 0, 1);
    const float g = maxf(dot(rd, norm(kGlow1)), 0), near = powf(g, 22), wide = powf(g, 4);
    const float hor = expf(-up * 9);
    V col = lerp3(v(0.012f, 0.012f, 0.017f), v(0.062f, 0.050f, 0.056f), thick * (0.10f + 0.95f * light));
    col = add(col, mul(v(0.95f, 0.27f, 0.070f), (0.80f * near + 0.085f * wide) * (0.05f + 0.85f * (1 - thick) + 0.85f * light * thick)));
    col = add(col, mul(v(0.50f, 0.075f, 0.030f), hor * wide * 0.55f));
    col = add(col, mul(v(1.0f, 0.50f, 0.18f), 0.35f * powf(g, 160)));
    if (state > 0) {
        const float b = maxf(dot(rd, norm(kBolt)), 0), bn = powf(b, 14), bw = powf(b, 3);
        col = add(col, mul(v(0.50f, 0.58f, 0.82f), state * (0.50f * bn + 0.09f * bw) * (0.10f + 1.3f * light * thick + 0.15f * (1 - thick))));
        float w;
        bolt_line(sx, sy, &w);
        col = add(col, mul(v(0.75f, 0.85f, 1.15f), state * (3.4f * ss(0.0030f, 0.0008f, w) + 0.50f * expf(-w * 130) + 0.12f * expf(-w * 18))));
    }
    return col;
}

// ---------------------------------------------------------------------------------------------- 2: over the clouds
static V rotz(V p, float a) { const float c = cosf(a), s = sinf(a); return v(c * p.x + s * p.y, -s * p.x + c * p.y, p.z); }
static V rotx(V p, float a) { const float c = cosf(a), s = sinf(a); return v(p.x, c * p.y + s * p.z, -s * p.y + c * p.z); }
static float isle(V p, float r, float deep, int seed, int detail) { // a floating rock: flat above, a hanging point below
    const float b = len(v(p.x, p.y * 0.8f + deep * 0.3f, p.z)) - r - deep;
    if (b > 2) return b;
    const float rad = sqrtf(p.x * p.x + p.z * p.z), k = cl(-p.y / deep, 0, 1);
    const float rr = r * powf(1 - k, 0.62f) * (1 + 0.45f * (fbm(v(p.x * 0.5f / r * 3 + seed, p.y * 0.25f, p.z * 0.5f / r * 3), 3) - 0.45f));
    float d = maxf((rad - rr) * 0.62f, maxf(p.y - 0.10f * r * (noise(v(p.x * 1.4f / r, seed, p.z * 1.4f / r)) - 0.5f), -p.y - deep));
    if (detail && d < 1.2f) d -= 0.42f * r * (ridged(v(p.x * 1.05f / r + seed, p.y * 0.42f / r, p.z * 1.05f / r), detail) - 0.45f) * ss(0.02f, -0.22f * r, p.y);
    return d * 0.62f;
}
static Hit map2(V p, int detail) {
    Hit h = {1e9f, 0};
#define ROCK(e) { const float d_ = (e); if (d_ < h.d) h = (Hit){d_, 0}; }
#define MARB(e) { const float d_ = (e); if (d_ < h.d) h = (Hit){d_, 1}; }
    // the great rock with the round temple
    const V a = sub(p, v(8.2f, 0.4f, 8.5f));
    ROCK(isle(a, 5.0f, 7.2f, 3, detail));
    {
        const float rad = sqrtf(a.x * a.x + a.z * a.z), bd = maxf(rad - 4.2f, fabsf(a.y - 3.3f) - 4.4f);
        if (bd > 1.0f) { MARB(bd); }
        else {
            for (int i = 0; i < 3; i++) MARB(maxf(rad - 3.7f + 0.22f * i, fabsf(a.y - 0.05f - 0.2f * i) - 0.12f));
            const float an = atan2f(a.z, a.x), st = 6.2831853f / 12, id = roundf(an / st);
            for (int k = -1; k <= 1; k++) {
                const int c = ((int)id + k + 24) % 12;
                const float t = c * st;
                const float cut = c == 1 ? 1.5f : c == 2 ? 2.7f : c == 0 ? 2.2f : 99;
                MARB(column(sub(a, v(2.85f * cosf(t), 0.55f, 2.85f * sinf(t))), 3.7f, 0.31f, cut, c * 5));
            }
            // the ring above, broken where the columns are, and what is left of the dome
            float gap = 0.35f * noise(v(a.x * 1.6f, a.y * 1.6f, 7)) + 0.55f - fabsf(fmodf(an - 0.45f + 9.42477f, 6.2831853f) - 3.14159f);
            const float ring = maxf(fabsf(rad - 2.85f) - 0.42f, fabsf(a.y - 4.78f) - 0.34f), cor = maxf(fabsf(rad - 2.85f) - 0.60f, fabsf(a.y - 5.18f) - 0.08f);
            MARB(maxf(minf(ring, cor), gap));
            const float dome = maxf(fabsf(len(v(a.x, (a.y - 5.0f) * 1.12f, a.z)) - 2.95f) - 0.13f, 5.2f - a.y);
            const float bite = 2.05f + 0.9f * noise(v(a.x * 0.9f, a.y * 0.9f, a.z * 0.9f)) - len(sub(a, v(2.5f, 7.3f, 0.6f)));
            MARB(maxf(dome * 0.85f, maxf(gap, bite)));
        }
    }
    // smaller rocks, some with a column left standing
    ROCK(isle(sub(p, v(0.2f, 5.6f, 17.f)), 2.2f, 3.6f, 9, detail));
    MARB(column(sub(p, v(-0.3f, 5.65f, 16.6f)), 3.3f, 0.36f, 2.5f, 3));
    MARB(column(sub(p, v(1.0f, 5.65f, 17.2f)), 3.3f, 0.36f, 99, 4));
    ROCK(isle(sub(p, v(17.5f, 6.6f, 21.f)), 3.4f, 5.4f, 14, detail));
    for (int i = 0; i < 3; i++) MARB(column(sub(p, v(15.9f + 1.5f * i, 6.6f, 20.4f)), 4.4f, 0.42f, i == 1 ? 2.4f : 99, 20 + i));
    ROCK(isle(sub(p, v(1.9f, -2.6f, 7.0f)), 1.25f, 1.9f, 21, detail));
    ROCK(isle(sub(p, v(13.4f, -3.0f, 5.4f)), 0.9f, 1.4f, 27, detail));
    ROCK(isle(sub(p, v(4.9f, 8.8f, 12.0f)), 0.75f, 1.1f, 33, detail));
    // columns adrift
    { V q = rotx(rotz(sub(p, v(3.4f, 3.2f, 7.6f)), 0.95f), 0.35f); MARB(maxf(column(add(q, v(0, 1.7f, 0)), 3.6f, 0.34f, 2.9f, 40), -(q.y + 1.3f + 0.3f * noise(mul(q, 3.f))))); }
    { V q = rotx(rotz(sub(p, v(13.4f, 8.6f, 11.5f)), -0.7f), -0.5f); MARB(maxf(column(add(q, v(0, 1.4f, 0)), 3.2f, 0.33f, 99, 41), -(q.y + 0.6f + 0.3f * noise(mul(q, 3.f))))); }
    // small fragments
    for (int i = 0; i < 9; i++) {
        const V c = v(1.5f + 14.f * r3(i, 1, 3), -3.5f + 12.5f * r3(i, 2, 3), 5.5f + 9.f * r3(i, 3, 3));
        const V q = rotx(rotz(sub(p, c), 6 * r3(i, 4, 3)), 6 * r3(i, 5, 3));
        const float s = 0.10f + 0.20f * r3(i, 6, 3), d = box(q, v(s, s * 0.7f, s * 1.3f));
        if (d < 1) { ROCK(d - 0.35f * s * (noise(mul(q, 2.2f / s)) - 0.3f)); } else ROCK(d);
    }
    return h;
}
static const V kSun2 = {0.42f, 0.30f, 0.86f};
static V sky2(V rd) {
    const float g = maxf(dot(rd, norm(kSun2)), 0), up = rd.y;
    V col = lerp3(v(0.045f, 0.105f, 0.112f), v(0.005f, 0.018f, 0.028f), ss(-0.05f, 0.55f, up));
    col = add(col, mul(v(1.00f, 0.66f, 0.27f), 0.26f * powf(g, 14) + 0.050f * powf(g, 3) + 0.75f * powf(g, 140)));
    const float u = maxf(up, -0.2f) + 0.45f;
    const V q = v(rd.x / u * 1.2f, 0, rd.z / u * 1.2f);
    const float w = fbm(v(q.x * 1.1f, 2, q.z * 1.1f), 4), n = fbm(v(q.x * 1.3f + 1.6f * w, 7, q.z * 2.3f + 1.2f * w), 7), n2 = fbm(v(q.x * 1.3f + 1.6f * w + 0.10f, 7, q.z * 2.3f + 1.2f * w + 0.12f), 6);
    const float t = ss(0.40f, 0.74f, n), l = cl(0.5f + 4 * (n - n2), 0, 1);
    const V cloud = add(mul(v(0.034f, 0.066f, 0.070f), 0.25f + 1.1f * l), mul(v(1.0f, 0.58f, 0.22f), (0.52f * powf(g, 9) + 0.055f * powf(g, 2)) * (0.10f + 1.2f * l)));
    return lerp3(col, cloud, 0.85f * t);
}
static float deck(V p) { // the sea of clouds: its density at a point
    const float n = fbm(v(p.x * 0.16f, p.y * 0.30f, p.z * 0.16f), 5);
    return cl((-5.6f - p.y) * 0.30f + (n - 0.42f) * 3.0f, 0, 1);
}

// ---------------------------------------------------------------------------------------------- the picture
static int g_scene;
static Hit map(V p, int detail) { return g_scene == 1 ? map1(p, detail) : map2(p, detail); }
static V normal(V p, float e) {
    const float d = map(p, 6).d;
    return norm(v(map(add(p, v(e, 0, 0)), 6).d - d, map(add(p, v(0, e, 0)), 6).d - d, map(add(p, v(0, 0, e)), 6).d - d));
}
static float march(V ro, V rd, float t, float far_, Hit *out) {
    for (int i = 0; i < 260 && t < far_; i++) {
        const Hit h = map(add(ro, mul(rd, t)), 5);
        if (h.d < 0.0007f * t) { *out = h; return t; }
        t += h.d * 0.85f;
    }
    return -1;
}
static float shadow(V p, V l, float far_) {
    float t = 0.06f, s = 1;
    for (int i = 0; i < 60 && t < far_; i++) {
        const float d = map(add(p, mul(l, t)), 3).d;
        s = minf(s, 9 * d / t);
        if (s < 0.01f) return 0;
        t += cl(d, 0.05f, 1.2f);
    }
    return cl(s, 0, 1);
}
static float occl(V p, V n) {
    float o = 0, k = 1;
    for (int i = 1; i <= 5; i++, k *= 0.62f) { const float h = 0.11f * i * i * 0.6f; o += (h - map(add(p, mul(n, h)), 4).d) * k; }
    return cl(1 - 0.75f * o, 0, 1);
}
static V shade(V p, V rd, Hit h, float t, float state, V *lamp) {
    const V n = normal(p, 0.0022f * t + 0.003f);
    const float ao = occl(p, n), up = 0.5f + 0.5f * n.y;
    const float grain = 0.72f + 0.55f * fbm(mul(p, 2.3f), 4), f = powf(1 - maxf(-dot(n, rd), 0), 4);
    V c;
    if (g_scene == 1) {
        const V l = norm(kGlow1), b = norm(kBolt), alb = h.m == 1 ? mul(v(0.62f, 0.56f, 0.50f), grain) : mul(v(0.20f, 0.175f, 0.165f), grain * grain * 1.1f);
        const float dl = maxf(dot(n, l), 0), wrap = maxf(0.35f + 0.65f * dot(n, l), 0);
        const float s = dl > 0 ? shadow(p, l, 24) : 0;
        c = mul(v(0.050f, 0.056f, 0.078f), up * ao * 1.3f);
        c = add(c, mul(v(3.6f, 0.95f, 0.24f), dl * s));
        c = add(c, mul(v(0.20f, 0.036f, 0.016f), wrap * ao));
        // a cold light from the camera's side so the front keeps its shape
        c = add(c, mul(v(0.125f, 0.135f, 0.165f), maxf(dot(n, norm(v(-0.75f, 0.42f, -0.50f))), 0) * ao * 1.7f));
        if (state > 0) c = add(c, mul(v(0.95f, 1.15f, 1.60f), state * (maxf(dot(n, b), 0) * (dot(n, b) > 0 ? shadow(p, b, 24) : 0) * 1.5f + 0.10f * up * ao)));
        // the fire inside the temple
        const V q = sub(v(8.7f, 12.2f, 0.75f), p);
        const float d2 = dot(q, q);
        c = add(c, mul(v(3.4f, 1.25f, 0.33f), maxf(0.25f + 0.75f * dot(n, norm(q)), 0) * ao * 1.1f / (0.5f + d2 * 1.15f)));
        c = had(c, h.m == 0 ? mul(alb, 0.30f + 0.70f * ss(-1.f, 10.f, p.y)) : alb); // wet and in the shade below
        c = add(c, mul(v(0.50f, 0.12f, 0.04f), f * 0.10f * ao * maxf(dot(rd, l), 0)));
    } else {
        const V l = norm(kSun2);
        V alb = h.m == 1 ? mul(v(0.80f, 0.68f, 0.52f), grain) : mul(v(0.27f, 0.235f, 0.20f), grain * grain * 1.1f);
        if (h.m == 0 && n.y > 0.55f) alb = lerp3(alb, v(0.16f, 0.19f, 0.10f), 0.6f * ss(0.55f, 0.85f, n.y));
        const float dl = maxf(dot(n, l), 0), s = dl > 0 ? shadow(p, l, 26) : 0;
        c = mul(v(0.040f, 0.085f, 0.095f), up * ao * 1.4f);
        c = add(c, mul(v(4.6f, 2.55f, 0.92f), dl * s));
        c = add(c, mul(v(0.34f, 0.19f, 0.070f), maxf(0.4f + 0.6f * dot(n, l), 0) * ao * 0.6f));
        c = add(c, mul(v(0.125f, 0.150f, 0.145f), maxf(dot(n, norm(v(-0.85f, 0.45f, -0.30f))), 0) * ao * 1.7f));
        const V q = sub(v(8.2f, 1.9f, 8.5f), p);
        c = add(c, mul(v(3.0f, 1.75f, 0.62f), maxf(0.2f + 0.8f * dot(n, norm(q)), 0) * ao / (0.8f + dot(q, q) * 0.55f) * (0.8f + 0.9f * state)));
        c = had(c, alb);
        c = add(c, mul(v(0.95f, 0.55f, 0.20f), f * (h.m == 1 ? 0.30f : 0.10f) * ao * maxf(dot(rd, l), 0)));
    }
    (void)lamp;
    return c;
}
// the threads of the Fates: curves in the picture's plane, from the sky's light down to the left and to the rocks
static float threads(float x, float y, float *core) {
    float g = 0, c = 0;
    static const float k[7][6] = {{1.02f, 1.10f, 0.60f, 0.62f, 0.10f, 0.10f}, {1.00f, 1.12f, 0.66f, 0.55f, 0.20f, -0.10f}, {1.06f, 1.10f, 0.72f, 0.66f, 0.34f, 0.44f},
                                  {0.98f, 1.12f, 0.55f, 0.74f, 0.02f, 0.40f}, {1.10f, 1.05f, 0.84f, 0.50f, 0.46f, -0.10f}, {1.14f, 1.02f, 0.92f, 0.62f, 0.62f, 0.30f}, {1.04f, 1.12f, 0.62f, 0.68f, 0.06f, 0.26f}};
    for (int i = 0; i < 7; i++) {
        float best = 9, at = 0;
        float px = k[i][0], py = k[i][1];
        for (int j = 1; j <= 60; j++) {
            const float t = j / 60.f, a = (1 - t) * (1 - t), b = 2 * t * (1 - t), e = t * t;
            const float qx = a * k[i][0] + b * k[i][2] + e * k[i][4], qy = a * k[i][1] + b * k[i][3] + e * k[i][5] + 0.006f * sinf(t * 21 + i);
            const float ex = (qx - px) * 1.7778f, ey = qy - py, u = cl((((x - px) * 1.7778f) * ex + (y - py) * ey) / (ex * ex + ey * ey), 0, 1);
            const float dx = (x - px) * 1.7778f - u * ex, dy = y - py - u * ey, d = sqrtf(dx * dx + dy * dy);
            if (d < best) best = d, at = t;
            px = qx, py = qy;
        }
        const float fade = ss(1.0f, 0.55f, at) * (0.55f + 0.45f * r3(i, 5, 5)), bead = 0.6f + 0.4f * noise(v(at * 60, i * 3.f, 1));
        c += fade * bead * ss(0.0019f, 0.0003f, best);
        g += fade * (0.40f * expf(-best * 170) + 0.12f * expf(-best * 32));
    }
    *core = c;
    return g;
}
static V pixel(float sx, float sy, float state) { // sx, sy: 0..1, from the left and from the bottom
    const float asp = 16.f / 9, u = (2 * sx - 1) * asp, w = 2 * sy - 1;
    V ro, look;
    float zoom;
    if (g_scene == 1) ro = v(-2.6f, 2.3f, -20.5f), look = v(5.7f, 8.0f, 3.f), zoom = 1.80f;
    else ro = v(-1.2f, -1.2f, -8.6f), look = v(4.3f, 2.1f, 8.f), zoom = 1.60f;
    const V f = norm(sub(look, ro)), r = norm(cross(v(0, 1, 0), f)), up = cross(f, r);
    const V rd = norm(add(mul(f, zoom), add(mul(r, u), mul(up, w))));
    Hit h = {0, 2};
    V col;
    if (g_scene == 1) {
        float t = march(ro, rd, 8, 90, &h);
        const V far_ = sky1(rd, state, sx, sy);
        float ts = -1;
        V ps = {0, 0, 0};
        if (rd.y < 0) { // the sea: a flat start, then a few steps on the waves
            ts = (0.25f - ro.y) / rd.y;
            for (int i = 0; i < 24; i++) { ps = add(ro, mul(rd, ts)); ts += (ps.y - sea_h(ps, 4)) * 0.55f; }
        }
        if (ts > 0 && (t < 0 || ts < t)) {
            const float e = 0.004f * ts + 0.01f, h0 = sea_h(ps, 7);
            const V n = norm(v(h0 - sea_h(add(ps, v(e, 0, 0)), 7), e, h0 - sea_h(add(ps, v(0, 0, e)), 7)));
            V rf = sub(rd, mul(n, 2 * dot(rd, n)));
            rf.y = fabsf(rf.y) + 0.01f;
            Hit hr;
            const float tr = march(add(ps, v(0, 0.1f, 0)), norm(rf), 0.3f, 45, &hr);
            V refl = sky1(norm(rf), state * 0.8f, 9, 9);
            if (tr > 0) refl = mul(shade(add(ps, mul(norm(rf), tr)), norm(rf), hr, tr + ts, state, NULL), 0.8f);
            const float fr = 0.03f + 0.97f * powf(1 - maxf(dot(n, mul(rd, -1)), 0), 5);
            col = add(mul(refl, cl(fr * 1.25f, 0, 1)), v(0.006f, 0.012f, 0.017f));
            const float crest = ss(0.30f, 0.62f, h0 + 0.35f * fbm(mul(ps, 1.7f), 4) - 0.10f);
            const float shore = ss(0.42f, 0.0f, cliff(v(ps.x, ps.y + 0.1f, ps.z), 4)) * ss(0.40f, 0.62f, fbm(mul(ps, 1.6f), 5) + 0.05f);
            const float foam = cl(0.26f * crest + 0.60f * shore, 0, 1);
            col = lerp3(col, add(v(0.085f, 0.085f, 0.10f), add(mul(v(0.55f, 0.16f, 0.07f), 0.45f), mul(v(0.35f, 0.42f, 0.55f), state * 0.7f))), foam * 0.75f);
            const float fog = 1 - expf(-ts * 0.009f);
            col = lerp3(col, sky1(norm(v(rd.x, 0.045f, rd.z)), state * 0.6f, 9, 9), cl(fog, 0, 0.92f));
        } else if (t > 0) {
            const V p = add(ro, mul(rd, t));
            col = shade(p, rd, h, t, state, NULL);
            const float fog = 1 - expf(-maxf(t - 12, 0) * 0.0085f), mist = 0.55f * expf(-maxf(p.y + 0.3f, 0) * 0.95f) * (0.35f + 0.9f * fbm(v(p.x * 0.35f, p.y * 0.6f, p.z * 0.35f), 4));
            col = lerp3(col, lerp3(mul(sky1(norm(v(rd.x, 0.07f, rd.z)), state * 0.5f, 9, 9), 0.35f), v(0.060f, 0.040f, 0.040f), 0.5f), cl(fog * 0.6f + mist, 0, 0.8f));
        } else col = far_;
        // light in the air around the low sun (the rain falls in the menu itself)
        const float g = maxf(dot(rd, norm(kGlow1)), 0);
        col = add(col, mul(v(0.50f, 0.115f, 0.035f), 0.10f * powf(g, 16)));
    } else {
        const float t = march(ro, rd, 4, 70, &h);
        const V l = norm(kSun2);
        const float g = maxf(dot(rd, l), 0);
        col = sky2(rd);
        const float end = t > 0 ? t : 70;
        if (t > 0) {
            col = shade(add(ro, mul(rd, t)), rd, h, t, state, NULL);
            col = lerp3(col, sky2(norm(v(rd.x, maxf(rd.y, 0.02f), rd.z))), cl(1 - expf(-maxf(t - 18, 0) * 0.028f), 0, 0.8f));
        }
        if (rd.y < 0.02f) { // the clouds below, from front to back
            float tr = 1;
            V acc = {0, 0, 0};
            const float j = r3((int)(sx * 7919), (int)(sy * 7907), 5);
            for (int i = 0; i < 46 && tr > 0.02f; i++) {
                const float s = 7 + 0.9f * (i + j) + 0.018f * i * i;
                if (s > end) break;
                const V p = add(ro, mul(rd, s));
                if (p.y > -2.5f) continue;
                const float d = deck(p) * ss(0.02f, -0.10f, rd.y);
                if (d <= 0) continue;
                const float lit = cl(1 - 1.1f * deck(add(p, mul(l, 1.3f))) , 0, 1), a = 1 - expf(-d * 0.55f);
                V c = add(mul(v(0.030f, 0.062f, 0.068f), 0.35f + 1.1f * lit), mul(v(1.0f, 0.58f, 0.22f), lit * (0.050f + 0.62f * powf(g, 7))));
                c = lerp3(c, sky2(norm(v(rd.x, 0.02f, rd.z))), cl(1 - expf(-maxf(s - 16, 0) * 0.03f), 0, 0.95f));
                acc = add(acc, mul(c, a * tr)), tr *= 1 - a;
            }
            col = add(acc, mul(col, tr));
        }
        // shafts of light from the sun
        const V sp = v(dot(l, r) / dot(l, f) * zoom, dot(l, up) / dot(l, f) * zoom, 0);
        const float ang = atan2f(w - sp.y, u - sp.x), rd2 = sqrtf((w - sp.y) * (w - sp.y) + (u - sp.x) * (u - sp.x));
        const float ray = ss(0.42f, 0.80f, fbm(v(cosf(ang) * 3.6f + 5, sinf(ang) * 3.6f + 5, 2), 4) + 0.12f);
        col = add(col, mul(v(1.0f, 0.62f, 0.26f), 0.15f * ray * expf(-rd2 * 1.15f)));
        float core;
        const float th = threads(sx, sy, &core), on = 0.22f + 0.78f * state;
        col = add(col, add(mul(v(1.0f, 0.70f, 0.28f), th * on), mul(v(1.0f, 0.86f, 0.55f), core * (0.30f + 1.0f * state))));
    }
    return col;
}
static float tone(float x) { // filmic, then sRGB
    x = maxf(x, 0) * 1.12f;
    x = (x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f);
    x = cl(x, 0, 1);
    return x <= 0.0031308f ? 12.92f * x : 1.055f * powf(x, 1 / 2.4f) - 0.055f;
}
int main(int n, char **a) {
    if (n < 7) return 1;
    g_scene = atoi(a[1]);
    const float state = (float)atof(a[2]);
    const int W = atoi(a[3]), H = atoi(a[4]), S = atoi(a[5]);
    uint8_t *px = malloc((size_t)W * H * 3);
#pragma omp parallel for schedule(dynamic, 4)
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float s[3] = {0, 0, 0};
            for (int i = 0; i < S * S; i++) {
                const V c = pixel((x + (i % S + 0.5f) / S) / W, 1 - (y + (i / S + 0.5f) / S) / H, state);
                s[0] += tone(c.x), s[1] += tone(c.y), s[2] += tone(c.z);
            }
            // the menu's side darker, the corners too, and a little grain so the sky has no bands
            const float fx = (float)x / W, fy = (float)y / H;
            const float side = lerp(0.42f, 1.f, ss(0.10f, 0.52f, fx)), vig = 1 - 0.38f * powf(fabsf(fy - 0.46f) * 1.75f, 3) - 0.18f * ss(0.82f, 1.05f, fx);
            const float g = (r3(x, y, 9) - 0.5f) * 0.014f;
            for (int k = 0; k < 3; k++) px[((size_t)y * W + x) * 3 + k] = (uint8_t)(cl(s[k] / (S * S) * side * vig + g, 0, 1) * 255 + 0.5f);
        }
    FILE *f = fopen(a[6], "wb");
    if (!f) return 1;
    fprintf(f, "P6 %d %d 255\n", W, H);
    fwrite(px, 1, (size_t)W * H * 3, f);
    return fclose(f) != 0;
}
