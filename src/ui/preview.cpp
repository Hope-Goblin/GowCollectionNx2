// preview.cpp: the start screen on a PC. preview <1|2> <0 en|1 es|2 fr> <folder>: every page as a picture, and the time a frame takes.
#include "launcher.h"
#include "ui.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#include "stb_image.h"
using namespace launcher;
static std::string g_dir;
struct Script : Host {
    struct Step { int frame; uint32_t button; const char *shot; };
    std::vector<Step> s;
    std::vector<uint32_t> px = std::vector<uint32_t>((size_t)ui::W * ui::H);
    int n = 0;
    uint64_t t = 1000000007ull * 5;
    double busy = 0;
    std::chrono::steady_clock::time_point t0;
    uint32_t *begin(int &stride) override { stride = ui::W, t0 = std::chrono::steady_clock::now(); return px.data(); }
    void end() override {
        busy += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        for (auto &e : s) if (e.frame == n && e.shot) save(e.shot);
        n++, t += 16666667;
    }
    void save(const char *name) {
        if (FILE *f = fopen((g_dir + "/" + name + ".ppm").c_str(), "wb")) {
            fprintf(f, "P6 %d %d 255\n", ui::W, ui::H);
            std::vector<uint8_t> o((size_t)ui::W * ui::H * 3);
            for (size_t i = 0; i < px.size(); i++) std::memcpy(&o[i * 3], &px[i], 3);
            fwrite(o.data(), 1, o.size(), f), fclose(f);
        }
    }
    uint32_t pressed() override { uint32_t b = 0; for (auto &e : s) if (e.frame == n) b |= e.button; return b; }
    bool alive() override { return n < 3000; }
    uint64_t now_ns() override { return t; }
    int asked = 0;
    void look() override { if (!asked) asked = n; }
    int news(std::string &v, std::string *w) override { if (!asked) return 0; if (n < asked + 60) return 1; v = "1.5", w[0] = "Faster loading, and the camera can be turned round.", w[1] = "Cargas más rápidas, y la cámara se puede invertir."; return 3; }
};
int main(int argc, char **a) {
    if (argc < 4) return 1;
    g_dir = a[3];
    Script h;
    h.s = {{100, 0, "main"}, {216, 0, "main_b"}, {300, Down, nullptr}, {301, A, nullptr}, {360, 0, "options"}, {361, Down, nullptr}, {362, Right, nullptr}, {363, Down, nullptr}, {364, Down, nullptr}, {365, Right, nullptr},
           {400, 0, "options2"}, {401, B, nullptr}, {402, Down, nullptr}, {403, A, nullptr}, {450, 0, "controls"}, {451, B, nullptr}, {452, Down, nullptr}, {453, A, nullptr}, {500, 0, "credits"}, {501, B, nullptr},
           {502, Y, nullptr}, {560, 0, "main2"}, {561, Down, nullptr}, {562, Down, nullptr}, {600, A, nullptr}, {660, 0, "loading"}, {720, 0, "problem"}, {730, Plus, nullptr}};
    if (std::getenv("NEWS")) h.s = {{10, Down, nullptr}, {11, A, nullptr}, {12, Up, nullptr}, {13, Up, nullptr}, {14, Up, nullptr}, {15, Right, nullptr}, {60, 0, "news_wait"}, {90, 0, "news_options"}, {91, B, nullptr}, {150, 0, "news_main"}, {160, Up, nullptr}, {161, A, nullptr}, {730, Plus, nullptr}};
    Setup s;
    s.game = a[1][0] - '0', s.console_language = a[2][0] - '0', s.version = "1.4  \xC2\xB7  Hope Goblin", s.options = g_dir + "/options.ini", s.seen = g_dir + "/seen.txt";
    remove(s.options.c_str());
    auto t0 = std::chrono::steady_clock::now();
    if (!open(h, s)) return 2;
    printf("open %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    const bool play = run();
    printf("%s after %d frames, %.1f ms a frame\n", play ? "play" : "exit", h.n, h.busy / h.n);
    while (h.n < 680) loading((h.n - 600) / 100.f, "shaders");
    problem("Not enough memory", "Open the Homebrew Menu by holding R while starting an installed game, then run this again.");
    close();
    return 0;
}
