// God of War I / II on the Switch 2: start, threads, memory, input, sound, exit.
#include "nx.h"
#include "nx_game.h"
#include "nx_update.h"
#include "vitart.h"
#include "spike.h"
#include "ui/launcher_nx.h"
#include "host_audio.h"
#include "host_input.h"
#include "gxm_window.h"
#include "trophy_banner.h"
#include "video_hd.h"
#include "android/native_window.h"
#include "android/droid.h"
#include <dirent.h>
#include <pthread.h>
#include <malloc.h>
#include <sys/stat.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstring>
#include <exception>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
extern "C" {
#include <switch2/memory/heap.h>
}
#undef _exit
#ifndef VERSION
#define VERSION "dev"
#endif

extern "C" {
extern u32 __nx_applet_exit_mode;
NX_NORETURN void __libnx_exit(int rc);
}
int vitart_main(int, char **);
namespace vt { bool writes_wait(int ms); }
namespace gvk::dk { bool stop(int ms); }

namespace nxp {
using ::Thread;
static std::atomic<bool> g_exit{false}, g_done{false};
static const std::string g_root = "/switch/gow-nx-sw2";
const std::string &root() { return g_root; }
static std::string game_dir() { return g_root + (GOW == 2 ? "/gow2" : "/gow1"); }
// Where the player puts the game: the unpacked folder (PCSA00126, or any other name), or what is in it. Before 1.5 it was in
// g_root/game, which still works. The folder is made here, so that it is there to paste into.
static const std::string g_paste = "/gow-game";
static std::string find_app(const std::string &name) {
    const std::string mark = "/exec/" + name + "_psp2_SCEA.psarc";
    auto holds = [&](const std::string &d) { struct stat st; return stat((d + mark).c_str(), &st) == 0; };
    mkdir(g_paste.c_str(), 0777);
    const std::string usual = g_paste + "/PCSA00126", before = g_root + "/game/PCSA00126";
    for (const std::string &d : {usual, g_paste, before}) if (holds(d)) return d;
    std::string found;
    if (DIR *dir = opendir(g_paste.c_str())) { // one or two folders down: a folder in a folder is an easy slip
        std::vector<std::string> subs;
        while (dirent *e = readdir(dir)) if (e->d_name[0] != '.' && subs.size() < 64) subs.push_back(g_paste + "/" + e->d_name);
        closedir(dir);
        for (const std::string &d : subs) if (found.empty() && holds(d)) found = d;
        for (const std::string &d : subs) if (found.empty() && holds(d + "/PCSA00126")) found = d + "/PCSA00126";
    }
    return found.empty() ? usual : found;
}

// An archive of the game begins with PSAR; one that is still encrypted begins with anything else. The menu's patch brings an
// index of its own, so the game would open such a copy, show a picture and then stop without a word.
static bool is_psarc(const std::string &path) {
    char m[4] = {};
    std::FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    const bool ok = std::fread(m, 1, 4, f) == 4 && !std::memcmp(m, "PSAR", 4);
    std::fclose(f);
    return ok;
}

void boot_mark(const char *what) {
    static std::mutex m;
    std::lock_guard<std::mutex> l(m);
    static bool first = true;
    if (std::FILE *f = std::fopen((game_dir() + "/boot.txt").c_str(), first ? "w" : "a")) {
        std::fprintf(f, "%8.3f %s\n", armTicksToNs(armGetSystemTick()) / 1e9, what);
        std::fclose(f);
        first = false;
    }
}

// The process ends through the applet, as an application closing itself: going back to the Homebrew Menu with the
// game's threads alive would crash it. The services close in __libnx_exit, and a thread of the game that still used one then
// (the renderer showing a picture, for one) stopped the program with an error. So they all stop first.
static Thread *g_main = nullptr;
static std::atomic<int> g_code{0};
static std::atomic<bool> g_closing{false};
static Handle g_threads[256]; // every thread of the game, the renderer and the sound; they never end (see entry())
static std::atomic<uint32_t> g_thread_n{0};
void thread_add() { const uint32_t i = g_thread_n++; if (i < 256) g_threads[i] = threadGetSelf()->handle; }
bool files_hold();
static void watchdog(void *) { svcSleepThread(4000000000ll); svcExitProcess(); }
static void stop_everything() {
    static Thread w;
    if (R_SUCCEEDED(threadCreate(&w, watchdog, nullptr, nullptr, 0x4000, 0x20, -2))) threadStart(&w); // should any of this get stuck
    const bool picture = gvk::dk::stop(1000), files = files_hold();
    char b[80];
    std::snprintf(b, sizeof b, "closing: picture %s, files %s", picture ? "stopped" : "busy", files ? "stopped" : "busy");
    boot_mark(b); // the last line: a paused thread may hold a lock of the C library
    const Handle me = threadGetSelf()->handle;
    for (uint32_t i = 0; i < std::min<uint32_t>(g_thread_n, 256); i++)
        if (g_threads[i] && g_threads[i] != me) svcSetThreadActivity(g_threads[i], ThreadActivity_Paused);
}
bool closing_fault() {
    if (!g_closing) return false;
    if (g_main && threadGetSelf() != g_main) for (;;) svcSleepThread(1000000000ll);
    svcExitProcess();
    return true;
}
[[noreturn]] void hard_exit(int code) {
    if (g_main && threadGetSelf() != g_main) { // the main thread leaves; this one waits for the end
        g_code = code, g_exit = true;
        for (;;) svcSleepThread(1000000000ll);
    }
    static std::atomic<bool> once{false};
    if (once.exchange(true)) for (;;) svcSleepThread(1000000000ll);
    if (code != 134 && !vt::writes_wait(15000)) vt::logf("nx: a save did not finish in 15 s"); // the last save reaches the card
    vt::logf("nx: exit (%d)", code);
    vt::log_flush();
    char b[64];
    std::snprintf(b, sizeof b, "exit %d", code);
    boot_mark(b);
    hostaudio::silence();
    g_closing = true;
    stop_everything();
    __nx_applet_exit_mode = 1;
    __libnx_exit(code);
}

unsigned memory_mb() { static const unsigned mb = (unsigned)((size_t)heapGetTotalSize() >> 20); return mb; }
uint8_t *guest_window() {
    static uint8_t *w = nullptr;
    if (w) return w;
    constexpr size_t n = 0x40000000;
    // aligned by hand: libounce's allocator takes alignments above 64 KB from a small reserve (128 MB at most)
    void *q = std::malloc(n + 0x200000);
    if (!q) return nullptr;
    uint8_t *p = reinterpret_cast<uint8_t *>(((uintptr_t)q + 0x1FFFFF) & ~(uintptr_t)0x1FFFFF);
    std::memset(p, 0, n);
    return w = p - 0x80000000ull;
}
} // namespace nxp

// ------------------------------------------------------------------ threads
namespace {
u64 g_cores = 0x7;
// main and Render (the game's two busy threads), command recording and sound get a core each when the process has
// six; every other thread shares the rest.
void profile(const std::string &n) {
    const Handle me = CUR_THREAD_HANDLE;
    std::vector<int> c;
    for (int i = 0; i < 16; i++) if (g_cores >> i & 1) c.push_back(i);
    const bool many = c.size() >= 5;
    s32 prio = 0x2C;
    int own = -1;
    if (n == "main") own = 0, prio = 0x2A;
    else if (n == "Render") own = 1, prio = 0x2A;
    else if (n == "gpu record") own = 2, prio = 0x2B;
    if (n == "audio" || n == "audio_out_thread" || n == "SndStreamThread") prio = 0x28;
    if (n == "read ahead" || n == "card writes") prio = 0x30; // whenever nobody else needs the time
    if (own >= 0 && own < (int)c.size()) svcSetThreadCoreMask(me, c[own], 1ull << c[own]);
    else {
        u64 m = 0;
        for (size_t i = many ? 3 : 0; i < c.size(); i++) m |= 1ull << c[i];
        if (m) svcSetThreadCoreMask(me, c.back(), m);
    }
    svcSetThreadPriority(me, prio);
}
// A finished thread waits for the next task: libnx does not give a detached thread's stack back.
struct Slot { std::function<void()> fn; std::string name; bool has = false; std::condition_variable cv; };
std::mutex g_pm;
std::vector<Slot *> g_parked;
void *entry(void *a) {
    Slot *s = static_cast<Slot *>(a);
    nxp::thread_add();
    for (;;) {
        profile(s->name);
        vt::spike::thread(s->name.c_str());
        s->fn();
        s->fn = nullptr;
        std::unique_lock<std::mutex> l(g_pm);
        s->has = false;
        g_parked.push_back(s);
        s->cv.wait(l, [&] { return s->has; });
    }
}
}
namespace vt {
void spawn_detached(std::function<void()> fn, const char *name) {
    {
        std::lock_guard<std::mutex> l(g_pm);
        if (!g_parked.empty()) {
            Slot *s = g_parked.back();
            g_parked.pop_back();
            s->fn = std::move(fn), s->name = name ? name : "?", s->has = true;
            s->cv.notify_one();
            return;
        }
    }
    auto *s = new Slot;
    s->fn = std::move(fn), s->name = name ? name : "?", s->has = true;
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 4u << 20); // recompiled code keeps guest frames on the host stack
    pthread_attr_setdetachstate(&at, PTHREAD_CREATE_DETACHED);
    pthread_t t;
    const int r = pthread_create(&t, &at, entry, s);
    pthread_attr_destroy(&at);
    if (r) fatal("pthread_create failed (%d) for %s", r, name ? name : "?");
}
void video_hd_open(const std::string &, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) {}
void video_hd_close() {}
bool video_hd_frame(int64_t, const uint8_t *&, uint32_t &, uint32_t &) { return false; }
bool video_hd_active() { return false; }
}

// ------------------------------------------------------------------ controls
namespace hostin {
static State read_pad() {
    static std::mutex m;
    std::lock_guard<std::mutex> l(m);
    static PadState pad;
    static bool init = false;
    if (!init) padConfigureInput(1, HidNpadStyleSet_NpadStandard), padInitializeDefault(&pad), init = true;
    padUpdate(&pad);
    const u64 b = padGetButtons(&pad);
    static const struct { u64 h; uint32_t v; } map[] = {
        {HidNpadButton_Up, 0x10}, {HidNpadButton_Right, 0x20}, {HidNpadButton_Down, 0x40}, {HidNpadButton_Left, 0x80},
        {HidNpadButton_Plus, 0x8}, {HidNpadButton_Minus, 0x1}, {HidNpadButton_StickL, 0x2}, {HidNpadButton_StickR, 0x4},
        {HidNpadButton_L, 0x400}, {HidNpadButton_R, 0x800}, {HidNpadButton_ZL, 0x100}, {HidNpadButton_ZR, 0x200},
        {HidNpadButton_B, 0x4000}, {HidNpadButton_A, 0x2000}, {HidNpadButton_Y, 0x8000}, {HidNpadButton_X, 0x1000}};
    State s;
    for (auto &e : map) if (b & e.h) s.buttons |= e.v;
    // round stick to the Vita's square range, 16% dead zone
    auto stick = [](HidAnalogStickState v, uint8_t &x, uint8_t &y) {
        float fx = v.x / 32767.f, fy = -v.y / 32767.f;
        const float m = std::min(1.f, std::sqrt(fx * fx + fy * fy)), big = std::max(std::fabs(fx), std::fabs(fy));
        if (m < 0.16f || big < 1e-4f) { x = y = 128; return; }
        x = (uint8_t)std::lround(std::clamp(128.f + fx * m / big * 127.f, 0.f, 255.f));
        y = (uint8_t)std::lround(std::clamp(128.f + fy * m / big * 127.f, 0.f, 255.f));
    };
    stick(padGetStickPos(&pad, 0), s.lx, s.ly), stick(padGetStickPos(&pad, 1), s.rx, s.ry);
    s.active = 4; // Nintendo button pictures
    return s;
}
State poll() { return read_pad(); }
}
namespace vt::droid {
ANativeWindow *window_take(uint32_t, uint32_t &gen) { gen = 1; return nullptr; }
void window_released(uint32_t) {}
bool window_visible() { return true; }
void window_size(int &w, int &h) { w = 1920, h = 1080; }
int refresh_rate() { return 60; }
bool pointer(float &, float &) { return false; }
Pad pad() { const hostin::State s = hostin::poll(); Pad p; p.buttons = s.buttons, p.lx = s.lx, p.ly = s.ly, p.rx = s.rx, p.ry = s.ry, p.active = 4; return p; }
bool key_down(int) { return false; }
void play_sound(const std::string &) {}
void notify(const std::string &t) { logf("notify: %s", t.c_str()); }
void session_ready() {}
void sair_do_jogo() { logf("nx: quit from the game menu"); nxp::g_exit = true; }
bool render_banner(const std::vector<uint8_t> &, char, const std::string &, const std::string &, uint32_t, std::vector<uint32_t> &, uint32_t &, uint32_t &, uint32_t &) { return false; }
[[noreturn]] void relaunch(const std::string &l) { logf("nx: the game asked to start %s", l.c_str()); nxp::hard_exit(0); }
}
namespace gvk {
namespace win {
bool create(const wchar_t *) { nxp::boot_mark("opening the game's window"); nwindowSetDimensions(nwindowGetDefault(), 1920, 1080); return true; }
void *hwnd() { return nwindowGetDefault(); }
void pump() {}
bool take_resized() { return false; }
bool take_capture() { return false; }
void mark_resized() {}
void request_close() { nxp::g_exit = true; }
void presented() { static bool once = false; if (!once) once = true, nxp::boot_mark("first picture shown"); }
bool closed() { return nxp::g_exit; }
bool rect(int &x, int &y, int &w, int &h) { x = y = 0, w = 1920, h = 1080; return true; }
bool pointer(float &, float &) { return false; }
bool focused() { return true; }
void notify(const std::string &t) { vt::logf("notify: %s", t.c_str()); }
void request_borderless(bool) {}
bool borderless() { return true; }
}
}

// ------------------------------------------------------------------ POSIX bits newlib lacks
extern "C" {
// not allowed by kaiHEN and never needed here (no mapped transfer memory)
Result __wrap_svcUnmapTransferMemory(Handle, void *, size_t) { return 0; }
// Eight of them, by file: a long level load does not hold the music's and the movie's reads.
static pthread_mutex_t g_pio[8] = {PTHREAD_MUTEX_INITIALIZER, PTHREAD_MUTEX_INITIALIZER, PTHREAD_MUTEX_INITIALIZER, PTHREAD_MUTEX_INITIALIZER,
                                   PTHREAD_MUTEX_INITIALIZER, PTHREAD_MUTEX_INITIALIZER, PTHREAD_MUTEX_INITIALIZER, PTHREAD_MUTEX_INITIALIZER};
// The kernel takes the pages of an IPC buffer away from the process while the call lasts: game memory never goes
// straight to the file system, it passes through this buffer (another thread touching the same page would crash).
static uint8_t *bounce(int k) { static uint8_t *b[8]; if (!b[k]) b[k] = static_cast<uint8_t *>(memalign(0x1000, 1 << 20)); return b[k]; } // under g_pio[k]
// closing: nothing is read or written any more (a call under way ends first)
}
bool nxp::files_hold() {
    int left = 1000;
    for (auto &m : g_pio) while (pthread_mutex_trylock(&m)) { if (left-- <= 0) return false; svcSleepThread(1000000); }
    return true;
}
extern "C" {
static ssize_t pio(int fd, uint8_t *buf, size_t n, off_t off, bool wr) {
    const int k = fd & 7;
    pthread_mutex_lock(&g_pio[k]);
    const off_t cur = lseek(fd, 0, SEEK_CUR);
    ssize_t done = -1;
    if (off < 0 || lseek(fd, off, SEEK_SET) == off) {
        done = 0;
        while ((size_t)done < n) {
            const size_t want = std::min<size_t>(n - done, 1 << 20);
            if (wr) std::memcpy(bounce(k), buf + done, want);
            const ssize_t r = wr ? write(fd, bounce(k), want) : read(fd, bounce(k), want);
            if (r < 0) { if (!done) done = -1; break; }
            if (!wr) std::memcpy(buf + done, bounce(k), r);
            done += r;
            if ((size_t)r < want) break;
        }
    }
    if (off >= 0 && cur >= 0) lseek(fd, cur, SEEK_SET);
    pthread_mutex_unlock(&g_pio[k]);
    return done;
}
ssize_t pread(int fd, void *b, size_t n, off_t o) { return pio(fd, (uint8_t *)b, n, o, false); }
ssize_t pwrite(int fd, const void *b, size_t n, off_t o) { return pio(fd, (uint8_t *)b, n, o, true); }
ssize_t nx_read(int fd, void *b, size_t n) { return pio(fd, (uint8_t *)b, n, -1, false); }
ssize_t nx_write(int fd, const void *b, size_t n) { return pio(fd, (uint8_t *)b, n, -1, true); }
}

// ------------------------------------------------------------------ start
static void message(const char *t) {
    consoleInit(nullptr);
    std::printf("\n\n  God of War %s\n\n%s\n\n  Press + to close.\n", GOW == 2 ? "II" : "I", t);
    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    while (appletMainLoop()) { padUpdate(&pad); if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break; consoleUpdate(nullptr); }
    consoleExit(nullptr);
}
int main(int, char **) {
    using namespace nxp;
    const std::string g = game_dir(), name = GOW == 2 ? "gow2" : "gow1";
    mkdir("/switch", 0777), mkdir(g_root.c_str(), 0777), mkdir(g.c_str(), 0777), mkdir((g + "/data").c_str(), 0777);
    boot_mark("main");
    std::remove((g + "/crash-before.txt").c_str()), std::rename((g + "/crash.txt").c_str(), (g + "/crash-before.txt").c_str()); // crash.txt is always this run's
    const AppletType at = appletGetAppletType();
    const size_t heap = (size_t)heapGetTotalSize(); // newlib's fake_heap_* read as 0 here: libounce's allocator owns the heap
    svcGetInfo(&g_cores, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0);
    char b[160];
    std::snprintf(b, sizeof b, "applet type %d, heap %zu MB, cores 0x%llx", (int)at, heap >> 20, (unsigned long long)g_cores);
    boot_mark(b);
    const int opened = screen_open(g, g + "/data/vitart_options.ini", GOW, VERSION "  \xC2\xB7  Hope Goblin");
    auto stop = [&](const char *mark, const char *const title[3], const std::string (&text)[3]) {
        boot_mark(mark);
        const int l = opened < 0 ? 0 : screen_language();
        if (screen_up()) screen_problem(title[l], text[l]); else message(text[0].c_str());
        return 0;
    };
    if (heap < (size_t)2000 << 20) {
        static const char *const t[3] = {"Not enough memory", "Falta memoria", "Pas assez de m\xC3\xA9moire"};
        return stop("not enough memory: started from the album?", t, {
            "The Homebrew Menu was opened from the album, which leaves very little memory.\n\nClose this, hold R while starting an installed game to open the Homebrew Menu, and run this again.",
            "El Homebrew Menu se abri\xC3\xB3 desde el \xC3\xA1lbum, que deja muy poca memoria.\n\nCierra esto, mant\xC3\xA9n R al iniciar un juego instalado para abrir el Homebrew Menu y abre esto de nuevo.",
            "Le Homebrew Menu a \xC3\xA9t\xC3\xA9 ouvert depuis l'album, qui laisse tr\xC3\xA8s peu de m\xC3\xA9moire.\n\nFerme ceci, maintiens R en lan\xC3\xA7" "ant un jeu install\xC3\xA9 pour ouvrir le Homebrew Menu, puis relance."});
    }
    struct stat st;
    std::string app = find_app(name);
    const std::string psarc = app + "/exec/" + name + "_psp2_SCEA.psarc", code = g + "/game.bin";
    const GameFile look = game_file_look(code);
    if (stat(psarc.c_str(), &st) != 0) {
        static const char *const t[3] = {"Put your game on the SD card", "Pon tu juego en la tarjeta SD", "Mets ton jeu sur la carte SD"};
        return stop("the game is not in gow-game", t, {
            "Copy your unpacked God of War Collection, the folder PCSA00126, into the folder gow-game of the SD card. This file has to be there:\n\n" + psarc.substr(1),
            "Copia tu God of War Collection descomprimido, la carpeta PCSA00126, en la carpeta gow-game de la tarjeta SD. Tiene que quedar este archivo:\n\n" + psarc.substr(1),
            "Copie ton God of War Collection d\xC3\xA9" "compress\xC3\xA9, le dossier PCSA00126, dans le dossier gow-game de la carte SD. Ce fichier doit s'y trouver :\n\n" + psarc.substr(1)});
    }
    if (!is_psarc(psarc)) {
        static const char *const t[3] = {"This copy of the game is encrypted", "Esta copia del juego est\xC3\xA1 cifrada", "Cette copie du jeu est chiffr\xC3\xA9" "e"};
        const std::string l = "\n\n" + psarc.substr(1);
        return stop("the game's archive is encrypted or damaged", t, {
            "The game's files are here, but they cannot be read: they are still encrypted, or damaged. Put a decrypted copy of the folder PCSA00126 in their place. This is the file that was checked:" + l,
            "Los archivos del juego est\xC3\xA1n aqu\xC3\xAD, pero no se pueden leer: siguen cifrados o est\xC3\xA1n da\xC3\xB1" "ados. Pon en su lugar una copia descifrada de la carpeta PCSA00126. Este es el archivo que se revis\xC3\xB3:" + l,
            "Les fichiers du jeu sont l\xC3\xA0, mais ils sont illisibles : encore chiffr\xC3\xA9s, ou ab\xC3\xAEm\xC3\xA9s. Mets \xC3\xA0 leur place une copie d\xC3\xA9" "chiffr\xC3\xA9" "e du dossier PCSA00126. Voici le fichier v\xC3\xA9rifi\xC3\xA9 :" + l});
    }
    if (stat((g + "/shaders.pak").c_str(), &st) != 0 || look == GameFile::Missing) {
        static const char *const t[3] = {"Your game files are missing", "Faltan tus archivos del juego", "Il manque tes fichiers du jeu"};
        const std::string l = "\n\n" + code.substr(1) + "\n" + g.substr(1) + "/shaders.pak";
        return stop("game files missing", t, {"These are made once on a PC, from your own copy of the game, and go on the SD card:" + l,
            "Se crean una vez en un PC, a partir de tu propia copia del juego, y van en la tarjeta SD:" + l, "Ils se cr\xC3\xA9" "ent une fois sur un PC, \xC3\xA0 partir de ta propre copie du jeu, et vont sur la carte SD :" + l});
    }
    auto bad_file = [&](GameFile r) {
        const bool old = r == GameFile::OtherVersion;
        static const char *const t1[3] = {"Make your game file again", "Vuelve a crear tu archivo del juego", "Refais ton fichier du jeu"};
        static const char *const t2[3] = {"The game file is damaged", "El archivo del juego est\xC3\xA1 da\xC3\xB1" "ado", "Le fichier du jeu est ab\xC3\xAEm\xC3\xA9"};
        const std::string l = "\n\n" + code.substr(1);
        return old ? stop("game.bin is for another version of the port", t1, {
            "This version of the port needs a new game file. Run the builder on your PC again and copy it here:" + l,
            "Esta versi\xC3\xB3n del port necesita un archivo del juego nuevo. Ejecuta otra vez el creador en tu PC y copia aqu\xC3\xAD:" + l,
            "Cette version du portage demande un nouveau fichier du jeu. Relance le cr\xC3\xA9" "ateur sur ton PC et copie-le ici :" + l})
            : stop("game.bin is damaged", t2, {"Copy it again from your PC:" + l, "C\xC3\xB3pialo otra vez desde tu PC:" + l, "Copie-le \xC3\xA0 nouveau depuis ton PC :" + l});
    };
    if (look != GameFile::Ok) return bad_file(look);
    if (screen_up() && !screen_run()) {
        boot_mark("closed from the start screen");
        screen_close();
        return 0;
    }
    update::leave();
    if (const GameFile r = game_file_load(code); r == GameFile::NotMapped) {
        static const char *const t[3] = {"kaiHEN could not load the game", "kaiHEN no pudo cargar el juego", "kaiHEN n'a pas pu charger le jeu"};
        return stop("game.bin could not be mapped", t, {
            "The game's code did not load. Update kaiHEN, restart the console and try again.\n\nIf it happens again, send boot.txt from this game's folder.",
            "El c\xC3\xB3" "digo del juego no carg\xC3\xB3. Actualiza kaiHEN, reinicia la consola e int\xC3\xA9ntalo de nuevo.\n\nSi vuelve a pasar, env\xC3\xADa boot.txt, que est\xC3\xA1 en la carpeta de este juego.",
            "Le code du jeu ne s'est pas charg\xC3\xA9. Mets kaiHEN \xC3\xA0 jour, red\xC3\xA9marre la console et r\xC3\xA9" "essaie.\n\nSi \xC3\xA7" "a recommence, envoie boot.txt, dans le dossier de ce jeu."});
    } else if (r != GameFile::Ok) return bad_file(r);
    boot_mark("game file loaded");
    std::set_terminate([] {
        const char *w = "std::terminate";
        static char buf[200];
        if (auto e = std::current_exception()) { try { std::rethrow_exception(e); } catch (const std::exception &x) { std::snprintf(buf, sizeof buf, "C++ exception: %s", x.what()), w = buf; } catch (...) {} }
        boot_mark(w), hard_exit(134);
    });
    std::signal(SIGABRT, [](int) { boot_mark("abort()"), hard_exit(134); });
    appletLockExit();
    appletSetIdleTimeDetectionExtension(AppletIdleTimeDetectionExtension_None);
    setenv("VITART_VULKAN", "1", 1);
    setenv("VITART_SPV_DIR", g.c_str(), 1);
    static std::string sa[] = {name, "--app", app, "--data", g + "/data", "--hle-vars", g + "/hlevars.txt", "--log", g + "/log.txt", name, "libc", "libfios2"};
    static std::vector<char *> av;
    for (auto &s : sa) av.push_back(s.data());
    // the button pictures: the menu's files with the Switch's, or the same ones with the game's own
    if (std::FILE *f = std::fopen((g + "/data/vitart_options.ini").c_str(), "r")) {
        char l[256];
        const std::string own = g + "/data/mods-playstation";
        struct stat st;
        while (std::fgets(l, sizeof l, f))
            if (!std::strncmp(l, "button_pictures=playstation", 27) && !stat((own + "/" + name + "_psp2_SCEA.psarc.vtpatch").c_str(), &st))
                setenv("VITART_MODS_DIR", own.c_str(), 1), boot_mark("PlayStation button pictures");
        std::fclose(f);
    }
    // the American game has complete French and Spanish texts: the console's language picks them
    // (a language= line in data/vitart_options.ini decides when it is there: en, es, fr)
    {
        bool own = false;
        if (std::FILE *f = std::fopen((g + "/data/vitart_options.ini").c_str(), "r")) {
            char l[256];
            while (std::fgets(l, sizeof l, f))
                if (!std::strncmp(l, "language=", 9)) own = true, setenv("VITART_SYS_LANG", !std::strncmp(l + 9, "es", 2) ? "3" : !std::strncmp(l + 9, "fr", 2) ? "2" : "1", 1);
            std::fclose(f);
        }
        u64 lc = 0;
        if (!own && R_SUCCEEDED(setInitialize())) {
            if (R_SUCCEEDED(setGetSystemLanguage(&lc))) {
                char lang[9] = {};
                std::memcpy(lang, &lc, 8);
                setenv("VITART_SYS_LANG", !std::strncmp(lang, "es", 2) ? "3" : !std::strncmp(lang, "fr", 2) ? "2" : "1", 1);
                std::snprintf(b, sizeof b, "console language %s", lang);
                boot_mark(b);
            }
            setExit();
        }
    }
    boot_mark("starting the game");
    g_main = threadGetSelf();
    screen_close(); // before the renderer opens the GPU
    vt::spawn_detached([] { const int r = vitart_main((int)av.size(), av.data()); vt::logf("nx: the game returned %d", r); g_exit = true; }, "start");
    uint32_t n = 0;
    while (appletMainLoop() && !g_exit) { svcSleepThread(50000000); if (++n % (n < 1200 ? 5 : 100) == 0) vt::log_flush(); } // then every 5 s: the card is also what the game reads from
    hard_exit(g_code);
}
