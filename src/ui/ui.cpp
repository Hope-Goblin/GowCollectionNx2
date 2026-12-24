#include "ui.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <unordered_map>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
extern "C" unsigned char *stbi_load_from_memory(const unsigned char *data, int len, int *w, int *h, int *comp, int want); // hle_gxm.cpp
extern "C" void stbi_image_free(void *p);
#include "ui_data.h"
namespace ui {
const Theme kTheme[2] = {
    {rgb(255, 150, 80), rgb(255, 226, 176), rgb(178, 82, 40), rgb(140, 24, 16), rgb(255, 170, 84), rgb(150, 84, 46), rgb(255, 132, 44)},
    {rgb(255, 214, 130), rgb(255, 244, 208), rgb(190, 134, 58), rgb(22, 74, 80), rgb(244, 200, 104), rgb(168, 136, 78), rgb(255, 214, 128)}};

// ---------------------------------------------------------------- letters
namespace {
struct Glyph { int x = 0, y = 0, w = 0, h = 0; float adv = 0; std::vector<uint8_t> a; };
struct Face { stbtt_fontinfo info; std::unordered_map<uint64_t, std::unique_ptr<Glyph>> made; };
Face g_face[fonts];
bool g_ready = false;
uint32_t next(const std::string &s, size_t &i) {
    const uint8_t c = (uint8_t)s[i++];
    int n = c < 0xC0 ? 0 : c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3;
    uint32_t v = n ? c & (0x3F >> n) : c;
    while (n-- && i < s.size()) v = v << 6 | ((uint8_t)s[i++] & 0x3F);
    return v;
}
const Glyph &glyph(Font f, int px, uint32_t cp) {
    auto &g = g_face[f].made[(uint64_t)px << 32 | cp];
    if (!g) {
        g = std::make_unique<Glyph>();
        const stbtt_fontinfo &in = g_face[f].info;
        const float s = stbtt_ScaleForMappingEmToPixels(&in, (float)px);
        int id = stbtt_FindGlyphIndex(&in, (int)cp), adv = 0, lsb = 0;
        if (!id) id = stbtt_FindGlyphIndex(&in, '?');
        stbtt_GetGlyphHMetrics(&in, id, &adv, &lsb);
        g->adv = adv * s;
        int x0, y0, x1, y1;
        stbtt_GetGlyphBitmapBox(&in, id, s, s, &x0, &y0, &x1, &y1);
        g->x = x0, g->y = y0, g->w = x1 - x0, g->h = y1 - y0;
        if (g->w > 0 && g->h > 0) g->a.resize((size_t)g->w * g->h), stbtt_MakeGlyphBitmap(&in, g->a.data(), g->w, g->h, g->w, s, s, id);
    }
    return *g;
}
uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t o = 0;
    for (int s = 0; s < 24; s += 8) o |= (uint32_t)((a >> s & 255) + ((float)(b >> s & 255) - (float)(a >> s & 255)) * t + 0.5f) << s;
    return o;
}
float frand() { return (float)std::rand() / (float)RAND_MAX; }
}
bool init() {
    if (g_ready) return true;
    const struct { const unsigned char *p; } f[fonts] = {{k_font_title}, {k_font_head}, {k_font_body}, {k_font_strong}};
    for (int i = 0; i < fonts; i++) if (!stbtt_InitFont(&g_face[i].info, f[i].p, stbtt_GetFontOffsetForIndex(f[i].p, 0))) return false;
    return g_ready = true;
}
int width(Font f, int px, const std::string &s) {
    float w = 0;
    for (size_t i = 0; i < s.size();) w += glyph(f, px, next(s, i)).adv;
    return (int)std::lround(w);
}

void text_on(uint32_t *px, int w, int h, Font f, int size, int x, int y, uint32_t c, const std::string &s) {
    float pen = (float)x;
    for (size_t i = 0; i < s.size();) {
        const Glyph &g = glyph(f, size, next(s, i));
        const int gx = (int)std::lround(pen) + g.x, gy = y + g.y;
        for (int r = 0; r < g.h; r++)
            for (int q = 0; q < g.w; q++)
                if (gx + q >= 0 && gy + r >= 0 && gx + q < w && gy + r < h) { uint32_t &d = px[(size_t)(gy + r) * w + gx + q]; d = mix(d, c, g.a[(size_t)r * g.w + q] / 255.f); }
        pen += g.adv;
    }
}

// ---------------------------------------------------------------- the page
Page::Page() : px((size_t)W * H), from(H, W), to(H, 0) {}
void Page::clear() {
    for (int y = 0; y < H; y++) {
        if (from[y] < to[y]) std::memset(&px[(size_t)y * W + from[y]], 0, (size_t)(to[y] - from[y]) * 4);
        from[y] = W, to[y] = 0;
    }
}
void Page::touch(int y, int x0, int x1) { from[y] = std::min(from[y], x0), to[y] = std::max(to[y], x1); }
inline void Page::put(int x, int y, uint32_t c, int a) { // premultiplied "over"
    if (a <= 0 || x < 0 || y < 0 || x >= W || y >= H) return;
    uint32_t &d = px[(size_t)y * W + x];
    const uint32_t ia = 255 - (uint32_t)a;
    uint32_t o = 0;
    for (int s = 0; s < 24; s += 8) o |= (((c >> s & 255) * (uint32_t)a + (d >> s & 255) * ia + 127) / 255) << s;
    d = o | ((uint32_t)a + ((d >> 24) * ia + 127) / 255) << 24;
}
void Page::rect(int x, int y, int w, int h, uint32_t c, int a) {
    for (int j = std::max(y, 0); j < std::min(y + h, H); j++) {
        touch(j, std::max(x, 0), std::min(x + w, W));
        for (int i = x; i < x + w; i++) put(i, j, c, a);
    }
}
void Page::plate(int x, int y, int w, int h, int a) {
    const int soft = std::min(w, 260);
    rect(x, y, w - soft, h, 0, a);
    for (int j = std::max(y, 0); j < std::min(y + h, H); j++) {
        touch(j, std::max(x, 0), std::min(x + w, W));
        for (int i = 0; i < soft; i++) { const float t = 1 - (float)i / soft; put(x + w - soft + i, j, 0, (int)(a * t * t * (3 - 2 * t))); }
    }
}
void Page::frame(int x, int y, int w, int h, uint32_t c, int a) { rect(x, y, w, 1, c, a), rect(x, y + h - 1, w, 1, c, a), rect(x, y + 1, 1, h - 2, c, a), rect(x + w - 1, y + 1, 1, h - 2, c, a); }
void Page::card(int x, int y, int w, int h, uint32_t edge) {
    rect(x, y, w, h, rgb(10, 8, 8), 176);
    frame(x, y, w, h, edge, 230), frame(x + 1, y + 1, w - 2, h - 2, edge, 230), frame(x + 7, y + 7, w - 14, h - 14, edge, 90);
    for (int k = 0; k < 4; k++) diamond(k & 1 ? x + w - 1 : x, k & 2 ? y + h - 1 : y, 6, edge);
}
void Page::diamond(int x, int y, int r, uint32_t c) {
    for (int j = -r; j <= r; j++) {
        if (y + j >= 0 && y + j < H) touch(y + j, std::max(x - r, 0), std::min(x + r + 1, W));
        for (int i = -r; i <= r; i++) if (const int d = r + 1 - std::abs(i) - std::abs(j); d > 0) put(x + i, y + j, c, d == 1 ? 140 : 255);
    }
}
void Page::arrow(int x, int y, int r, bool right, uint32_t c) {
    for (int j = -r; j <= r; j++) {
        if (y + j >= 0 && y + j < H) touch(y + j, std::max(x - r, 0), std::min(x + r + 1, W));
        for (int i = -r; i <= r; i++) {
            const float d = (float)(r - (right ? i : -i)) * 0.5f - (float)std::abs(j) + 0.5f;
            if (d > 0) put(x + i, y + j, c, d < 1 ? (int)(255 * d) : 255);
        }
    }
}
void Page::meander(int x, int y, int w, int u, uint32_t c, int a) {
    static const char *const k[7] = {"11111110", "10000010", "10111010", "10100010", "10111110", "10000000", "11111111"};
    for (int j = 0; j < 7 * u; j++) {
        if (y + j < 0 || y + j >= H) continue;
        touch(y + j, std::max(x, 0), std::min(x + w, W));
        for (int i = 0; i < w; i++) if (k[j / u][i / u % 8] == '1') put(x + i, y + j, c, a);
    }
}
int Page::run(Font f, int size, int x, int y, uint32_t top, uint32_t bottom, int a, const std::string &s) {
    float pen = (float)x;
    for (size_t i = 0; i < s.size();) {
        const Glyph &g = glyph(f, size, next(s, i));
        const int gx = (int)std::lround(pen) + g.x;
        for (int r = 0; r < g.h; r++) {
            const int py = y + g.y + r;
            if (py < 0 || py >= H) continue;
            touch(py, std::clamp(gx, 0, W), std::clamp(gx + g.w, 0, W));
            const uint32_t c = top == bottom ? top : mix(top, bottom, std::clamp(1.f - (float)(y - py) / (size * 0.72f), 0.f, 1.f));
            for (int q = 0; q < g.w; q++) if (const int v = g.a[(size_t)r * g.w + q]) put(gx + q, py, c, v * a / 255);
        }
        pen += g.adv;
    }
    return (int)std::lround(pen);
}
int Page::text(Font f, int size, int x, int y, uint32_t c, const std::string &s, int a) {
    run(f, size, x + 1, y + 2, 0, 0, a * 5 / 8, s); // a soft shadow: the picture behind moves
    return run(f, size, x, y, c, c, a, s);
}
int Page::text_right(Font f, int size, int right, int y, uint32_t c, const std::string &s) { return text(f, size, right - width(f, size, s), y, c, s); }
int Page::metal(Font f, int size, int x, int y, uint32_t top, uint32_t bottom, const std::string &s) {
    const int d = size / 30 + 1;
    run(f, size, x + d, y + d, 0, 0, 210, s), run(f, size, x + 2 * d, y + 2 * d, 0, 0, 90, s);
    return run(f, size, x, y, top, bottom, 255, s);
}
int Page::wrap(Font f, int size, int x, int y, int w, int line, uint32_t c, const std::string &s) {
    std::string row;
    size_t i = 0;
    auto flush = [&] { text(f, size, x, y, c, row), y += line, row.clear(); };
    while (i < s.size()) {
        size_t e = i;
        while (e < s.size() && s[e] != ' ' && s[e] != '\n') e++;
        const std::string word = s.substr(i, e - i), longer = row.empty() ? word : row + " " + word;
        if (!row.empty() && width(f, size, longer) > w) flush(), row = word;
        else row = longer;
        if (e < s.size() && s[e] == '\n') flush();
        i = e + 1;
    }
    if (!row.empty()) flush();
    return y;
}
int Page::button(int x, int y, const std::string &b, const std::string &what) {
    constexpr int R = 19, size = 26;
    const bool sides = b == "<>"; // the two directions, drawn
    const int tw = sides ? 34 : width(Strong, 24, b), w = std::max(2 * R, tw + 24), cy = y - 9;
    for (int j = -R; j <= R; j++) {
        touch(cy + j, x, x + w);
        for (int i = 0; i < w; i++) {
            const float dx = i < R ? R - i - 0.5f : i >= w - R ? i - (w - R) + 0.5f : 0.f, d = R - std::sqrt(dx * dx + (float)(j * j));
            if (d > 0) put(x + i, cy + j, kText, d < 1 ? (int)(230 * d) : 230);
        }
    }
    if (sides) arrow(x + w / 2 - 10, cy, 7, false, rgb(24, 18, 16)), arrow(x + w / 2 + 10, cy, 7, true, rgb(24, 18, 16));
    else run(Strong, 24, x + (w - tw) / 2, y - 1, rgb(24, 18, 16), rgb(24, 18, 16), 255, b);
    return text(Body, size, x + w + 13, y, kText, what) + 38;
}

// ---------------------------------------------------------------- the picture
static bool picture(const unsigned char *p, size_t n, std::vector<uint32_t> &out) {
    int w = 0, h = 0, c = 0;
    unsigned char *px = stbi_load_from_memory(p, (int)n, &w, &h, &c, 4);
    const bool ok = px && w == W && h == H;
    if (ok) out.resize((size_t)W * H), std::memcpy(out.data(), px, out.size() * 4);
    if (px) stbi_image_free(px);
    return ok;
}
bool Backdrop::load(int game) {
    game_ = game;
    if (!picture(k_scene_a, k_scene_a_size, a_) || !picture(k_scene_b, k_scene_b_size, b_)) {
        a_.assign((size_t)W * H, 0xFF100C0Bu), b_.clear(); // text still reads on a plain dark ground
        return false;
    }
    return true;
}
void Backdrop::step(float dt) {
    time_ += dt;
    if (game_ == 1) { // lightning: one stroke and a weaker echo, never two close together
        if (flash_ < 0 && time_ >= next_) flash_ = 0;
        if (flash_ >= 0) {
            flash_ += dt;
            const float t = flash_;
            k_ = 0.80f * (t < 0.05f ? t / 0.05f : std::exp(-(t - 0.05f) * 5.2f)) + (t > 0.34f ? 0.26f * std::exp(-(t - 0.34f) * 3.6f) * std::min(1.f, (t - 0.34f) / 0.08f) : 0);
            if (t > 2.6f) flash_ = -1, k_ = 0, next_ = time_ + 7 + 9 * frand();
        }
    } else k_ = 0.5f - 0.5f * std::cos(time_ * 0.62f); // the threads breathe

    const size_t want = game_ == 1 ? 70 : 90;
    while (sparks_.size() < want) sparks_.push_back({0, 0, 0, 0, 0, 0, 0});
    for (Spark &s : sparks_) {
        s.life += dt;
        if (s.life >= s.total) {
            const bool first = s.total == 0;
            s.total = 5 + 7 * frand(), s.life = first ? s.total * frand() : 0;
            s.size = 1.1f + 2.0f * std::pow(frand(), 3.f);
            if (game_ == 1) s.x = W * (0.42f + 0.62f * frand()), s.y = H * (0.70f + 0.35f * frand()), s.vx = -26 - 34 * frand(), s.vy = -40 - 60 * frand();
            else s.x = W * (0.10f + 0.95f * frand()), s.y = H * frand(), s.vx = -5 + 10 * frand(), s.vy = -6 - 12 * frand();
            if (first) s.x += s.vx * s.life, s.y += s.vy * s.life;
        }
        const float wind = std::sin(s.y * 0.011f + time_ * 0.8f) * std::cos(s.x * 0.007f - time_ * 0.5f);
        s.x += (s.vx + wind * (game_ == 1 ? 46 : 16)) * dt, s.y += (s.vy + wind * 9) * dt;
    }
    if (game_ == 1) {
        while (rain_.size() < 170) rain_.push_back({W * 1.15f * frand(), H * frand(), 1500 + 900 * frand(), 26 + 34 * frand(), 0.05f + 0.11f * frand()});
        for (Drop &d : rain_) {
            d.y += d.v * dt, d.x -= d.v * 0.13f * dt;
            if (d.y > H + 60) d.y = -60 - 200 * frand(), d.x = W * 1.15f * frand();
        }
    }
}
static inline void glow(uint32_t &d, float r, float g, float b) {
    const int R = std::min(255, (int)(d & 255) + (int)r), G = std::min(255, (int)(d >> 8 & 255) + (int)g), B = std::min(255, (int)(d >> 16 & 255) + (int)b);
    d = 0xFF000000u | rgb((uint32_t)R, (uint32_t)G, (uint32_t)B);
}
void Backdrop::draw(uint32_t *out, int stride, float shown) {
    const float k = b_.empty() ? 0 : std::clamp(k_, 0.f, 1.f);
    const unsigned m = (unsigned)(k * 256 + 0.5f), f = (unsigned)(std::clamp(shown, 0.f, 1.f) * 256 + 0.5f), ka = (256 - m) * f, kb = m * f; // 16.16
    for (int y = 0; y < H; y++) {
        const uint8_t *a = reinterpret_cast<const uint8_t *>(&a_[(size_t)y * W]);
        uint8_t *d = reinterpret_cast<uint8_t *>(out + (size_t)y * stride);
        if (f == 256 && !m) { std::memcpy(d, a, W * 4); continue; }
        if (!m) { for (int i = 0; i < W * 4; i++) d[i] = (uint8_t)(a[i] * f >> 8); continue; }
        const uint8_t *b = reinterpret_cast<const uint8_t *>(&b_[(size_t)y * W]);
        for (int i = 0; i < W * 4; i++) d[i] = (uint8_t)((a[i] * ka + b[i] * kb) >> 16);
    }
    const float sr = (float)(kTheme[game_ - 1].spark & 255), sg = (float)(kTheme[game_ - 1].spark >> 8 & 255), sb = (float)(kTheme[game_ - 1].spark >> 16 & 255);
    for (const Spark &s : sparks_) {
        const float t = s.life / s.total, l = shown * std::min(1.f, 5 * t) * (1 - t) * (game_ == 1 ? 1.f : 0.75f), rad = s.size * 3.4f;
        for (int y = std::max(0, (int)(s.y - rad)); y <= std::min(H - 1, (int)(s.y + rad)); y++)
            for (int x = std::max(0, (int)(s.x - rad)); x <= std::min(W - 1, (int)(s.x + rad)); x++) {
                const float q = ((x - s.x) * (x - s.x) + (y - s.y) * (y - s.y)) / (s.size * s.size), e = l * std::max(0.f, 1 - q / 11.6f) / (1 + q * q);
                if (e > 0.01f) glow(out[(size_t)y * stride + x], sr * e, sg * e, sb * e);
            }
    }
    for (const Drop &d : rain_)
        for (int i = 0; i < (int)d.len; i++) {
            const int y = (int)d.y + i, x = (int)(d.x - 0.13f * i);
            if (x < 0 || y < 0 || x >= W || y >= H) continue;
            const float l = 255 * shown * d.a * (1 + 1.6f * k) * (float)i / d.len;
            glow(out[(size_t)y * stride + x], l * 0.82f, l * 0.86f, l);
        }
}
void lay(uint32_t *out, int stride, const Page &p, float alpha) {
    const uint32_t k = (uint32_t)(std::clamp(alpha, 0.f, 1.f) * 256 + 0.5f);
    if (!k) return;
    for (int y = 0; y < H; y++) {
        const int a = p.from[y], b = p.to[y];
        if (a >= b) continue;
        const uint32_t *s = &p.px[(size_t)y * W];
        uint32_t *d = out + (size_t)y * stride;
        for (int x = a; x < b; x++) {
            uint32_t v = s[x];
            if (!v) continue;
            if (k < 256) v = ((v & 0xFF00FFu) * k >> 8 & 0xFF00FFu) | ((v >> 8 & 0xFF00FFu) * k & 0xFF00FF00u);
            const uint32_t ia = 256 - (v >> 24) - (v >> 31);
            d[x] = 0xFF000000u | ((v & 0xFFFFFFu) + (((d[x] & 0xFF00FFu) * ia >> 8 & 0xFF00FFu) | ((d[x] & 0x00FF00u) * ia >> 8 & 0x00FF00u)));
        }
    }
}
void slab(uint32_t *out, int stride, float fx, float fy, int w, int h, const Theme &t, float alpha) {
    const int x0 = (int)fx, y0 = (int)std::lround(fy);
    for (int y = std::max(0, y0); y < std::min(H, y0 + h); y++)
        for (int i = 0; i < w && x0 + i < W; i++) {
            uint32_t &d = out[(size_t)y * stride + x0 + i];
            const float u = 1 - (float)i / w, a = i < 5 ? alpha : alpha * 0.86f * u * (2 - u);
            d = 0xFF000000u | mix(d & 0xFFFFFFu, i < 5 ? t.accent_edge : t.accent, a);
        }
}
}
