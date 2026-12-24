// Trophy notice: dark panel, the trophy's own picture, its name and "Trophy earned" in the game's language.
#include "trophy_banner.h"
#include "stb_image.h"
#include "ui/ui.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
namespace gvk {
namespace {
constexpr uint32_t kBg = 0x1B1A1D;
uint32_t mixc(uint32_t a, uint32_t b, uint32_t k) { // b over a, k 0..255
    uint32_t o = 0;
    for (int s = 0; s < 24; s += 8) o |= (((a >> s & 255) * (255 - k) + (b >> s & 255) * k + 127) / 255) << s;
    return o;
}
void text(std::vector<uint32_t> &px, int W, int H, ui::Font f, int size, std::string s, int x, int y, int x1, uint32_t col) {
    if (ui::width(f, size, s) > x1 - x) {
        while (!s.empty() && ui::width(f, size, s + "\xE2\x80\xA6") > x1 - x) {
            do s.pop_back(); while (!s.empty() && ((uint8_t)s.back() & 0xC0) == 0x80); // whole characters
            if (!s.empty() && (uint8_t)s.back() >= 0xC0) s.pop_back();
        }
        s += "\xE2\x80\xA6";
    }
    ui::text_on(px.data(), W, H, f, size, x, y, col, s);
}
}
bool render_trophy_banner(const TrophyBanner &t, uint32_t, BannerImage &out) {
    constexpr int W = 720, H = 120, R = 18, I = 88, P = 16;
    std::vector<uint32_t> px((size_t)W * H, kBg);
    const uint32_t tier = t.tier == 'P' ? 0xB9D6EA : t.tier == 'G' ? 0xE6B94A : t.tier == 'S' ? 0xC4C9CF : 0xC98A56;
    for (int y = 0; y < H; y++) for (int x = 0; x < 6; x++) px[(size_t)y * W + x] = tier;
    int iw = 0, ih = 0, ic = 0;
    if (uint8_t *img = t.icon_png.empty() ? nullptr : stbi_load_from_memory(t.icon_png.data(), (int)t.icon_png.size(), &iw, &ih, &ic, 4)) {
        for (int y = 0; y < I; y++) for (int x = 0; x < I; x++) { // box filter: the pictures are 240 pixels wide
            const int x0 = x * iw / I, x1 = std::max(x0 + 1, (x + 1) * iw / I), y0 = y * ih / I, y1 = std::max(y0 + 1, (y + 1) * ih / I);
            uint32_t s[4] = {}, n = 0;
            for (int v = y0; v < y1; v++) for (int u = x0; u < x1; u++, n++) for (int k = 0; k < 4; k++) s[k] += img[((size_t)v * iw + u) * 4 + k];
            px[(size_t)(P + y) * W + 6 + P + x] = mixc(kBg, s[0] / n << 16 | s[1] / n << 8 | s[2] / n, s[3] / n);
        }
        stbi_image_free(img);
    }
    static const char *w[3][5] = {{"Trophy earned", "Platinum", "Gold", "Silver", "Bronze"},
                                  {"Trophée obtenu", "Platine", "Or", "Argent", "Bronze"},
                                  {"Trofeo conseguido", "Platino", "Oro", "Plata", "Bronce"}};
    const char *e = std::getenv("VITART_SYS_LANG");
    const int l = e && *e == '3' ? 2 : e && *e == '2' ? 1 : 0, k = t.tier == 'P' ? 1 : t.tier == 'G' ? 2 : t.tier == 'S' ? 3 : 4, x = 6 + P + I + 18;
    if (!ui::init()) return false;
    text(px, W, H, ui::Strong, 33, t.name, x, 54, W - 24, 0xF4F1EC);
    text(px, W, H, ui::Body, 26, std::string(w[l][0]) + " \xE2\x80\x93 " + w[l][k], x, 89, W - 24, tier);
    for (uint32_t &p : px) p |= 0xFF000000u;
    out.px = std::move(px), out.w = W, out.h = H, out.radius = R;
    out.row_from.assign(H, 0), out.row_to.assign(H, W);
    for (int y = 0; y < R; y++) {
        const double dy = R - y - .5;
        const uint32_t cut = (uint32_t)std::ceil(R - std::sqrt(std::max(0., (double)R * R - dy * dy)));
        out.row_from[y] = out.row_from[H - 1 - y] = cut, out.row_to[y] = out.row_to[H - 1 - y] = W - cut;
    }
    return true;
}
}
