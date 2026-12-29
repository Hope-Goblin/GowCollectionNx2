// Loads the game's code from the player's own game file and hands it to the runtime. See game_file.h.
#include "nx.h"
#include "game_file.h"
#include "nx_game.h"
#include "nx_thumb.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <malloc.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>
#ifdef __linux__
#include <sys/mman.h>
#else
#include <switch.h>
extern "C" Result __nx_jit_map_code(void *rx, void *src, size_t size); // libkaihen: asks kaiHEN's loader for the mapping
#endif
namespace nxp {
namespace {
arc_host_api g_host;
StaticModule g_mod[3];
bool g_up = false;
int bind(const void *api, uint8_t *mem) {
    if (static_cast<const arc_host_api *>(api)->abi != ARC_HOST_ABI || mem != guest_window()) return -1;
    std::memcpy(&g_host, api, sizeof g_host);
    return 0;
}
// The functions the translator left with a stop where a jump table was (nx_thumb.cpp): they start with a jump to the
// interpreter instead. Every game file made so far has them; the player does not have to make it again.
constexpr uint32_t kRun[] = {
#if GOW == 2
    0x81072FAC,             // how a save ended
#else
    0x81064106, 0x81064984, // the save screen, how a save ended
#endif
    0x821008D4, 0x82106AD4, // libfios2: what an error of a file means
};
struct Range { arc_func *tab; uint32_t lo, n; } g_code[3]; // the game, libc, libfios2
std::unordered_map<uint32_t, uint32_t> g_stubs; // calls to the system or another module: where they are, and their number
arc_func thumb_find(uint32_t a) {
    for (const Range &m : g_code) if (const uint32_t i = ((a & ~1u) - m.lo) >> 1; i < m.n) return m.tab[i];
    return nullptr;
}
bool thumb_import(arc_ctx *c, uint32_t stub) {
    const auto it = g_stubs.find(stub);
    if (it == g_stubs.end()) return false;
    g_host.import_call(c, it->second, stub);
    return true;
}
void thumb_stop(arc_ctx *c, uint32_t pc, const char *why) { g_host.fatal(c, pc, why); }
void send_to_thumb(uint8_t *code, uint32_t addr) { // code: arc_func(ctx), as it is before it is mapped
    const uint32_t i[4] = {0x52800001u | (addr & 0xFFFF) << 5, 0x72A00001u | (addr >> 16) << 5, 0x58000051u, 0xD61F0220u}; // mov w1, addr; ldr x17, next; br x17
    void (*const to)(arc_ctx *, uint32_t) = thumb_run;
    std::memcpy(code, i, 16), std::memcpy(code + 16, &to, 8);
}
uint64_t total(const uint8_t *p, size_t bytes) { // pack_game.py's
    const uint64_t *a = reinterpret_cast<const uint64_t *>(p);
    const size_t n = bytes / 8;
    uint64_t s[4] = {}, r = n;
    size_t i = 0;
    for (; i + 4 <= n; i += 4) s[0] += a[i], s[1] += a[i + 1], s[2] += a[i + 2], s[3] += a[i + 3];
    for (; i < n; i++) s[i & 3] += a[i];
    for (uint64_t v : s) r = (r ^ v) * 0x9E3779B97F4A7C15ull, r ^= r >> 29;
    return r;
}
bool head(int fd, gf_file &h) { return read(fd, &h, sizeof h) == (ssize_t)sizeof h; }
GameFile check(const gf_file &h) {
    if (std::memcmp(h.magic, "GOWGAME", 8) || h.game != (uint32_t)GOW) return GameFile::Damaged;
    if (h.abi != GF_ABI) return GameFile::OtherVersion;
    if (h.size < 0x1000 || h.size > (256u << 20) || h.size & 0xFFF || h.relocs > h.size / 8) return GameFile::Damaged;
    return GameFile::Ok;
}
}
GameFile game_file_look(const std::string &path) {
    const int fd = open(path.c_str(), O_RDONLY);
    if (fd < 0) return GameFile::Missing;
    gf_file h;
    const GameFile r = head(fd, h) ? check(h) : GameFile::Damaged;
    if (r != GameFile::Ok) { close(fd); return r; }
    const off_t want = (off_t)(sizeof h + h.size + ((h.relocs * 4 + 7) & ~7ull)), is = lseek(fd, 0, SEEK_END);
    close(fd);
    return is == want ? r : GameFile::Damaged;
}
GameFile game_file_load(const std::string &path) {
    if (g_up) return GameFile::Ok;
    const int fd = open(path.c_str(), O_RDONLY);
    if (fd < 0) return GameFile::Missing;
    gf_file h;
    GameFile r = head(fd, h) ? check(h) : GameFile::Damaged;
    if (r != GameFile::Ok) { close(fd); return r; }
    const size_t rel = (h.relocs * 4 + 7) & ~7ull, all = h.size + rel;
    uint8_t *img = static_cast<uint8_t *>(memalign(0x1000, all + 0xFFF & ~(size_t)0xFFF));
    size_t have = 0;
    while (img && have < all) {
        const ssize_t n = read(fd, img + have, std::min<size_t>(all - have, 1 << 20));
        if (n <= 0) break;
        have += (size_t)n;
    }
    close(fd);
    if (!img || have != all || total(img, all) != h.sum) { free(img); return GameFile::Damaged; }
#ifdef __linux__
    uint8_t *at = static_cast<uint8_t *>(mmap(nullptr, h.size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0));
    if (at == MAP_FAILED) return GameFile::NotMapped;
#else
    virtmemLock();
    uint8_t *at = static_cast<uint8_t *>(virtmemFindCodeMemory(h.size, 0x1000));
    VirtmemReservation *rv = at ? virtmemAddReservation(at, h.size) : nullptr;
    virtmemUnlock();
    if (!rv) { free(img); return GameFile::NotMapped; }
#endif
    const uint32_t *places = reinterpret_cast<const uint32_t *>(img + h.size);
    for (uint64_t i = 0; i < h.relocs; i++) {
        uint64_t v;
        if (places[i] > h.size - 8 || (std::memcpy(&v, img + places[i], 8), v > h.size)) return GameFile::Damaged;
        const uint64_t to = v;
        v += (uint64_t)at, std::memcpy(img + places[i], &v, 8);
        uint32_t key;
        if (places[i] < 8) continue;
        std::memcpy(&key, img + places[i] - 8, 4); // an arc_func_entry: the address in the game, then the function
        for (const uint32_t f : kRun) if (key == f && to + 24 <= h.size) send_to_thumb(img + to, f);
    }
    auto here = [&](const void *p) { return img + (static_cast<const uint8_t *>(p) - at); }; // an address of the image, before it is mapped
    gf_head g;
    std::memcpy(&g, img, sizeof g);
    auto put = [&](void *slot, const void *v) { std::memcpy(here(slot), &v, 8); };
    put(g.mem, guest_window()), put(g.host, &g_host);
    arc_func *tab[3];
    uint32_t lo[3], n[3];
    for (int i = 0; i < 3; i++) {
        std::memcpy(&lo[i], here(g.mod[i].lo), 4), std::memcpy(&n[i], here(g.mod[i].n), 4);
        if (!(tab[i] = static_cast<arc_func *>(calloc(n[i], sizeof(arc_func))))) return GameFile::NotMapped;
        put(g.mod[i].tab, tab[i]);
    }
#ifdef __linux__
    std::memcpy(at, img, h.size), free(img);
    __builtin___clear_cache((char *)at, (char *)at + h.size);
    if (mprotect(at, h.size, PROT_READ | PROT_EXEC)) return GameFile::NotMapped;
#else
    armDCacheFlush(img, h.size);
    const Result rc = __nx_jit_map_code(at, img, h.size); // from here on these pages are the code: never freed
    if (R_FAILED(rc)) {
        char b[64];
        std::snprintf(b, sizeof b, "the code could not be mapped (0x%x)", rc), boot_mark(b);
        return GameFile::NotMapped;
    }
    armICacheInvalidate(at, h.size);
#endif
    for (int i = 0; i < 3; i++) {
        unsigned c = 0;
        const arc_func_entry *f = g.mod[i].get_table(&c);
        for (unsigned k = 0; k < c; k++) if (const uint32_t at_ = (f[k].key - lo[i]) >> 1; at_ < n[i]) tab[i][at_] = f[k].fn;
        g_mod[i] = {g.mod[i].name, bind, g.mod[i].get_table, g.mod[i].get_segments, g.mod[i].get_module};
    }
    for (int m = 0; m < 3; m++) {
        g_code[m] = {tab[m], lo[m], n[m]};
        const arc_module_info *info = g.mod[m].get_module();
        for (unsigned i = 0; i < info->import_count; i++) if (info->imports[i].kind == 0) g_stubs[info->imports[i].stub] = info->imports[i].nid;
    }
    thumb_setup({guest_window(), thumb_find, thumb_import, thumb_stop});
    g_up = true;
    return GameFile::Ok;
}
const StaticModule *find_module(const char *n) { if (g_up) for (auto &m : g_mod) if (!std::strcmp(m.name, n)) return &m; return nullptr; }
}
