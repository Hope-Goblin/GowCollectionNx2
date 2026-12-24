// Loads the game's code from the player's own game file and hands it to the runtime. See game_file.h.
#include "nx.h"
#include "game_file.h"
#include "nx_game.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <malloc.h>
#include <unistd.h>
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
        v += (uint64_t)at, std::memcpy(img + places[i], &v, 8);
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
    g_up = true;
    return GameFile::Ok;
}
const StaticModule *find_module(const char *n) { if (g_up) for (auto &m : g_mod) if (!std::strcmp(m.name, n)) return &m; return nullptr; }
}
