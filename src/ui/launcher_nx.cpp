// The start screen on the console: its window (a plain framebuffer, handed back before the renderer opens its own), the
// controller, and the loading page that stays up while the game's thread prepares.
#include "../nx.h"
#include "launcher_nx.h"
#include "launcher.h"
#include "../nx_update.h"
#include <switch.h>
#include <atomic>
#include <cstdio>
#include <cstring>
namespace nxp {
namespace {
struct Console : launcher::Host {
    Framebuffer fb{};
    bool up = false;
    PadState pad{};
    uint64_t held_since = 0, last_repeat = 0;
    uint32_t held = 0;
    bool open() {
        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&pad);
        padUpdate(&pad); // the A that started the program is not a choice here
        NWindow *w = nwindowGetDefault();
        if (R_FAILED(nwindowSetDimensions(w, 1920, 1080)) || R_FAILED(framebufferCreate(&fb, w, 1920, 1080, PIXEL_FORMAT_RGBA_8888, 2))) return false;
        if (R_FAILED(framebufferMakeLinear(&fb))) { framebufferClose(&fb); return false; }
        return up = true;
    }
    void shut() { if (up) framebufferClose(&fb), up = false; }
    uint32_t *begin(int &stride) override {
        u32 s = 0;
        void *p = up ? framebufferBegin(&fb, &s) : nullptr;
        stride = (int)(s / 4);
        return static_cast<uint32_t *>(p);
    }
    void end() override { framebufferEnd(&fb); }
    uint64_t now_ns() override { return armTicksToNs(armGetSystemTick()); }
    bool alive() override { return appletMainLoop(); }
    std::string version, dir;
    void look() override { update::start(dir, version.c_str()); }
    int news(std::string &v, std::string *what) override {
        const update::State s = update::state();
        if (s == update::Newer) { v = update::news().version; for (int i = 0; i < 3; i++) what[i] = update::news().what[i]; }
        return (int)s;
    }
    uint32_t pressed() override {
        padUpdate(&pad);
        auto to = [](u64 b) {
            uint32_t o = 0;
            static const struct { u64 h; uint32_t v; } m[] = {{HidNpadButton_A, launcher::A}, {HidNpadButton_B, launcher::B}, {HidNpadButton_X, launcher::X}, {HidNpadButton_Y, launcher::Y},
                {HidNpadButton_Plus, launcher::Plus}, {HidNpadButton_AnyUp, launcher::Up}, {HidNpadButton_AnyDown, launcher::Down}, {HidNpadButton_AnyLeft, launcher::Left}, {HidNpadButton_AnyRight, launcher::Right}};
            for (auto &e : m) if (b & e.h) o |= e.v;
            return o;
        };
        uint32_t down = to(padGetButtonsDown(&pad));
        const uint32_t dir = to(padGetButtons(&pad)) & (launcher::Up | launcher::Down | launcher::Left | launcher::Right);
        const uint64_t t = now_ns();
        if (dir != held) held = dir, held_since = last_repeat = t;
        else if (dir && t - held_since > 380000000ull && t - last_repeat > 110000000ull) down |= dir, last_repeat = t;
        return down;
    }
};
Console g_con;
std::atomic<bool> g_loading{false}, g_want{false}, g_given{true};
std::atomic<float> g_share{0};
std::atomic<const char *> g_what{"code"};
std::string g_mark; // a small file that says how the last start went
void mark(char c) { if (std::FILE *f = std::fopen(g_mark.c_str(), "w")) std::fputc(c, f), std::fclose(f); }
void unmark() { std::remove(g_mark.c_str()); }
char g_was = 0;
}

int screen_open(const std::string &dir, const std::string &options, int game, const char *version) {
    g_mark = dir + "/start.mark";
    if (std::FILE *f = std::fopen(g_mark.c_str(), "r")) g_was = (char)std::fgetc(f), std::fclose(f);
    if (g_was == 's') { // the start screen itself did not survive last time: once without it
        boot_mark("start screen left out: it did not open the last time");
        unmark();
        return -1;
    }
    launcher::Setup s;
    s.game = game, s.options = options, s.seen = root() + "/messages.txt", s.version = version;
    u64 lc = 0;
    if (R_SUCCEEDED(setInitialize())) {
        if (R_SUCCEEDED(setGetSystemLanguage(&lc))) { char l[9] = {}; std::memcpy(l, &lc, 8); s.console_language = !std::strncmp(l, "es", 2) ? 1 : !std::strncmp(l, "fr", 2) ? 2 : 0; boot_mark(l); }
        setExit();
    }
    mark('s');
    if (!g_con.open() || !launcher::open(g_con, s)) {
        boot_mark("no start screen: the window did not open");
        g_con.shut(), launcher::close(), unmark();
        return -1;
    }
    g_con.version = std::string(version, std::strcspn(version, " ")), g_con.dir = dir;
    if (update::stopped_last_time(dir)) boot_mark("version check turned off: the last one did not come back"), launcher::set("update_check", "0");
    boot_mark("start screen");
    return launcher::language();
}
bool screen_run() {
    unmark(); // it opened
    return launcher::run();
}
bool screen_up() { return g_con.up; }
int screen_language() { return launcher::language(); }
void screen_problem(const std::string &title, const std::string &text) { unmark(), launcher::problem(title, text), screen_close(); }
void screen_close() { if (g_con.up) launcher::fade(), g_con.shut(), launcher::close(); }

void loading_begin() {
    if (!g_con.up) return;
    if (g_was == 'l') { // the last loading page never reached the game: this time the window is free before anything else starts
        boot_mark("loading page left out: the last start did not get past it");
        screen_close(), unmark();
        return;
    }
    mark('l');
    g_given = false, g_loading = true;
}
bool loading_frame() { // main thread; false once the window went to the game
    if (!g_loading) return false;
    if (g_want) {
        launcher::loading(1, "start");
        screen_close();
        g_loading = false, g_given = true;
        return false;
    }
    launcher::loading(g_share, g_what);
    return true;
}
void loading_step(float share, const char *what) { g_share = share, g_what = what; }
void loading_take_window() { // the game's side, right before it opens its own window
    g_want = true;
    for (int i = 0; i < 3000 && !g_given; i++) svcSleepThread(1000000);
}
void loading_done() { unmark(); } // the first picture of the game is on the screen
}
