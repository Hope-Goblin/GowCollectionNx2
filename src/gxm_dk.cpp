// The renderer on drako3d (deko3d's API for the Switch 2 GPU): the same interface as the runtime's gxm_vk.cpp (gxm_api.inc).
// Written by Guto Recomp for the first Switch (gow-collection-nx, MIT); reworked here for the Switch 2 by Hope Goblin (MIT).
//
// Drawing, targets, textures, depth and stencil, the options' smoothing/sharpness/colour passes, the trophy notice, and the
// choice of the picture's height by the GPU's time (Auto resolution). Left out: PBR materials, replaced movies and
// ultrawide, which this port does not use.
//
// Shaders: the game's programs, translated on the PC (shaders/) and compiled with uam2 into shaders.pak, which is indexed
// by the FNV-1a 64 of the original program and loaded whole before the first picture.
//
// Memory: two picture slots, each with a ring for data (vertices, indices, uniforms, texture uploads) and command memory;
// textures and targets in 64 MB blocks; image and sampler descriptors in fixed tables that are bound once per command
// list.
#ifdef __SWITCH__
#include "gxm_vk.h"
#include "gxm_overlay.h"
#include "gxm_window.h"
#include "nx.h"
#include "spike.h"
#include "trophy_banner.h"
#include "dk_shaders.h"

#include <switch.h>
#include <drako3d.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
namespace vt {
std::string data_path();
void spawn_detached(std::function<void()> fn, const char *name); // nx_platform.cpp
}

namespace vt {
void logf(const char *fmt, ...); // core.cpp
void log_flush();
}

// Diagnostics: the last steps stay in a ring in memory and go to the log when the API reports an error (a GPU error shows up
// one picture later, at the fence). The first VITART_DK_TRACE steps also go straight to
// the file.
static int g_trace = -1;
static char g_tr[512][224];
static uint32_t g_tr_n = 0;
static int g_ring = -1; // the ring of steps (VITART_DK_RING=1): one snprintf per draw is expensive
#define DKT(...)                                                                                                           do {                                                                                                                       if (g_trace < 0) {                                                                                                         g_trace = getenv("VITART_DK_TRACE") ? atoi(getenv("VITART_DK_TRACE")) : 0;                                             g_ring = getenv("VITART_DK_RING") ? atoi(getenv("VITART_DK_RING")) : 0;                                            }                                                                                                                      if (g_trace > 0 || g_ring > 0) {                                                                                           std::snprintf(g_tr[g_tr_n++ % 512], 224, __VA_ARGS__);                                                                 if (g_trace > 0) {                                                                                                         g_trace--;                                                                                                             vt::logf("dkt: %s", g_tr[(g_tr_n - 1) % 512]);                                                                         vt::log_flush();                                                                                                   }                                                                                                                  }                                                                                                                  } while (0)
static void dkt_dump() {
    static bool done = false;
    if (done) return;
    done = true;
    const uint32_t n = g_tr_n < 512 ? g_tr_n : 512;
    vt::logf("dk: last %u steps before the error:", n);
    for (uint32_t i = g_tr_n - n; i != g_tr_n; i++) vt::logf("dkt %u: %s", i, g_tr[i % 512]);
    vt::log_flush();
}

namespace gvk::dk {
constexpr uint32_t kGfxAA = 0, kGfxUpscale = 1, kGfxSharp = 2, kGfxAniso = 3, kGfxGamma = 4, kGfxSat = 5, kGfxVibrance = 6,
                   kGfxDither = 7, kGfxCount = 8;
#include "gxm_api.inc"
void set_gfx(uint32_t id, uint32_t v);
bool set_render_scale_f(float s);
namespace {

std::recursive_mutex g_lock;
std::string g_err;
DkDevice g_dev = nullptr;
DkQueue g_queue = nullptr;

uint64_t now_ns() { return armTicksToNs(armGetSystemTick()); }
struct Timer {
    uint64_t &acc, t0;
    explicit Timer(uint64_t &a) : acc(a), t0(now_ns()) {}
    ~Timer() { acc += now_ns() - t0; }
};
Stats g_stats;

uint64_t fnv(const void *p, size_t n, uint64_t h = 0xCBF29CE484222325ull) {
    const uint8_t *b = static_cast<const uint8_t *>(p);
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3ull;
    return h;
}

bool fail(const char *what) {
    g_err = what;
    vt::logf("dk: %s", what);
    return false;
}

void dbg_cb(void *, const char *ctx, DkResult r, const char *msg) {
    dkt_dump();
    vt::logf("dk: error in %s: %d %s", ctx ? ctx : "?", (int)r, msg ? msg : "");
    vt::log_flush();
}

DkMemBlock mem_block(uint32_t size, uint32_t flags) {
    DkMemBlockMaker m;
    dkMemBlockMakerDefaults(&m, g_dev, (size + DK_MEMBLOCK_ALIGNMENT - 1) & ~(DK_MEMBLOCK_ALIGNMENT - 1));
    m.flags = flags;
    return dkMemBlockCreate(&m);
}

// ---------------------------------------------------------------- image memory
// Large blocks with a free list (offset -> size), first fit; an image larger than a block gets one
// dela.
struct Alloc {
    int block = -1;
    uint32_t off = 0, size = 0;
};
struct Heap {
    // all of it before the first picture: a new block while playing is a visible stop
    void reserve(uint32_t n) {
        for (uint32_t i = 0; i < n; i++) {
            DkMemBlock mb = mem_block(chunk, flags);
            if (!mb) return;
            blocks.push_back(mb), free.emplace_back(), free.back()[0] = chunk;
        }
    }
    uint32_t flags = 0, chunk = 64u << 20;
    std::vector<DkMemBlock> blocks;
    std::vector<std::map<uint32_t, uint32_t>> free;
    uint64_t used = 0; // bytes given out

    bool alloc(uint32_t size, uint32_t align, Alloc &a) {
        size = (size + 255) & ~255u;
        if (align < 256) align = 256;
        for (size_t b = 0; b < blocks.size(); b++) {
            auto &fl = free[b];
            for (auto it = fl.begin(); it != fl.end(); ++it) {
                const uint32_t start = (it->first + align - 1) & ~(align - 1), end = it->first + it->second;
                if (start + size > end) continue;
                const uint32_t o = it->first;
                fl.erase(it);
                if (start > o) fl[o] = start - o;
                if (start + size < end) fl[start + size] = end - start - size;
                a = {(int)b, start, size}, used += size;
                return true;
            }
        }
        const uint32_t bs = std::max(chunk, (size + align + 0xFFFFu) & ~0xFFFFu);
        const vt::spike::Timer spent(vt::spike::image);
        DkMemBlock mb = mem_block(bs, flags);
        if (!mb) return false;
        blocks.push_back(mb);
        free.emplace_back();
        free.back()[0] = bs;
        vt::logf("dk: image memory grew to %zu blocks (%u MB more)", blocks.size(), bs >> 20);
        return alloc(size, align, a);
    }
    void release(const Alloc &a) {
        if (a.block < 0) return;
        used -= a.size;
        auto &fl = free[a.block];
        uint32_t o = a.off, s = a.size;
        auto nx = fl.lower_bound(o);
        if (nx != fl.end() && o + s == nx->first) s += nx->second, nx = fl.erase(nx);
        if (nx != fl.begin()) {
            auto pv = std::prev(nx);
            if (pv->first + pv->second == o) o = pv->first, s += pv->second, fl.erase(pv);
        }
        fl[o] = s;
    }
    DkMemBlock block(const Alloc &a) const { return blocks[a.block]; }
};
Heap g_img_heap;

// ---------------------------------------------------------------- descriptors
constexpr uint32_t kMaxImgDesc = 16384, kMaxSmpDesc = 512;
DkMemBlock g_desc_mem = nullptr;
DkImageDescriptor *g_img_desc = nullptr;
DkSamplerDescriptor *g_smp_desc = nullptr;
DkGpuAddr g_img_desc_gpu = 0, g_smp_desc_gpu = 0;
std::vector<uint32_t> g_img_desc_free;
uint32_t g_smp_count = 0;
std::unordered_map<uint32_t, uint32_t> g_samplers; // key -> index

struct Img {
    DkImageLayout lay;
    DkImage im;
    Alloc a;
    uint32_t w = 0, h = 0, mips = 1;
    DkImageFormat fmt = DkImageFormat_None;
    uint32_t desc = UINT32_MAX; // its sampling descriptor
    bool ok = false;
};

void img_free(Img &im) {
    if (!im.ok) return;
    g_img_heap.release(im.a);
    if (im.desc != UINT32_MAX) g_img_desc_free.push_back(im.desc);
    im = Img{};
}

bool img_make(Img &im, uint32_t w, uint32_t h, DkImageFormat fmt, uint32_t flags, uint32_t mips = 1) {
    DkImageLayoutMaker lm;
    dkImageLayoutMakerDefaults(&lm, g_dev);
    lm.flags = flags;
    lm.format = fmt;
    lm.dimensions[0] = w, lm.dimensions[1] = h;
    lm.mipLevels = mips;
    dkImageLayoutInitialize(&im.lay, &lm);
    if (!g_img_heap.alloc((uint32_t)dkImageLayoutGetSize(&im.lay), dkImageLayoutGetAlignment(&im.lay), im.a))
        return fail("no memory for an image");
    dkImageInitialize(&im.im, &im.lay, g_img_heap.block(im.a), im.a.off);
    im.w = w, im.h = h, im.mips = mips, im.fmt = fmt, im.ok = true;
    if (g_img_desc_free.empty()) return fail("no image descriptors left");
    im.desc = g_img_desc_free.back();
    g_img_desc_free.pop_back();
    DkImageView v;
    dkImageViewDefaults(&v, &im.im);
    dkImageDescriptorInitialize(&g_img_desc[im.desc], &v, false, false);
    return true;
}

// Anisotropic filter (graphics option): 1 = off, else 2/4/8/16 samples for the linear samplers with mips. Part of the key:
// changing the option makes new samplers (the old ones stay in the table, which has room).
std::atomic<uint32_t> g_aniso{1};
uint32_t sampler_idx(bool lin_mag, bool lin_min, uint32_t au, uint32_t av, bool mipped, bool mip_lin, uint32_t bias) {
    const uint32_t an = mipped && lin_min ? g_aniso.load() : 1;
    const uint32_t key = lin_mag | lin_min << 1 | (au & 7) << 2 | (av & 7) << 5 | (uint32_t)mipped << 8 | (uint32_t)mip_lin << 9 |
                         (bias & 63) << 10 | an << 16;
    auto it = g_samplers.find(key);
    if (it != g_samplers.end()) return it->second;
    if (g_smp_count >= kMaxSmpDesc) return 0;
    auto wrap = [](uint32_t m) {
        switch (m) {
        case 0: case 4: return DkWrapMode_Repeat;
        case 1: return DkWrapMode_MirroredRepeat;
        case 5: return DkWrapMode_ClampToBorder;
        default: return DkWrapMode_ClampToEdge;
        }
    };
    DkSampler s;
    dkSamplerDefaults(&s);
    s.magFilter = lin_mag ? DkFilter_Linear : DkFilter_Nearest;
    s.minFilter = lin_min ? DkFilter_Linear : DkFilter_Nearest;
    s.mipFilter = mipped ? (mip_lin ? DkMipFilter_Linear : DkMipFilter_Nearest) : DkMipFilter_None;
    s.wrapMode[0] = wrap(au), s.wrapMode[1] = wrap(av), s.wrapMode[2] = DkWrapMode_ClampToEdge;
    s.lodClampMax = mipped ? 1000.f : 0.25f;
    s.lodBias = mipped ? ((float)(bias & 63) - 31.f) / 8.f : 0.f;
    if (an > 1) s.maxAnisotropy = (float)an;
    const uint32_t i = g_smp_count++;
    dkSamplerDescriptorInitialize(&g_smp_desc[i], &s);
    return g_samplers[key] = i;
}

// ---------------------------------------------------------------- picture slots: data ring and commands
constexpr uint32_t kSlots = 2;
constexpr uint32_t kRing = 48u << 20, kRingSlack = 1u << 20; // the 1 MB uniform window may reach past the end
constexpr uint32_t kUBWindow = 1u << 20;
constexpr uint32_t kCmdMem = 4u << 20, kCmdChunk = 256u << 10;
struct Slot {
    DkMemBlock ring = nullptr, cmd = nullptr, up = nullptr, ts = nullptr;
    uint8_t *ring_cpu = nullptr;
    DkGpuAddr ring_gpu = 0;
    uint32_t cmd_used = 0, up_used = 0;
    std::vector<DkMemBlock> extra; // command memory beyond the reserved one (freed when the slot comes back)
    DkFence fence;
    bool pending = false;
    bool mid = false; // the stamp of the end of drawing (before presenting) is in this slot
    uint32_t waits = 0; // pairs of stamps around the wait for the swapchain's image (one bit per pass)
};
Slot g_slots[kSlots];
// Test options of vitart_options.ini: dk_tile=N (tiled cache of NxN, 0 off), dk_depth=24|32
uint32_t g_tile = 0; // Switch 2: off
bool g_z24 = true;
// GPU time per target: stamps at each change of target (or copy), from byte 48 of the slot's stamp block
constexpr uint32_t kMarks = 240;
constexpr uint32_t kWaitTs = 48 + 16 * kMarks; // 2 passes x (before, after) the wait for the swapchain
uint32_t g_mark_key[2][kMarks];
uint32_t g_nmarks[2] = {};
uint32_t g_cur_key = 0;
struct PassAcc { uint64_t ns = 0; uint32_t n = 0; };
std::map<uint32_t, PassAcc> g_pass;
uint64_t g_gpu_draw_ns = 0, g_gpu_all_ns = 0; // GPU time of the drawing alone and of the whole slot, for the slots that present
uint32_t g_gpu_frames = 0;
uint64_t g_fgb_acc = 0;
double g_fgb_tot = 0, g_fgb_fg = 0, g_fgb_last = 0; // last: GPU ms of the newest finished picture
uint32_t g_fgb_n = 0;
uint64_t g_fgb_hold = 0; // until this tick, no change of height
uint32_t g_si = 0;           // the current slot
uint32_t g_ring_off = 0;
uint32_t g_ring_flushed = 0; // the ring is CPU cached: what was already written back before submitting
bool g_open = false;         // the current slot is taking commands
bool g_up_any = false;       // texture uploads in the upload list
DkCmdBuf g_cmd = nullptr, g_up = nullptr;

// GPU time per draw (dk_gpu_diag=1): in one of every kDiagEvery slots, a stamp before and after each draw; summed by target
// and shader pair, and a ranking in the log every kDiagFrames sampled slots.
bool g_diag = false;
constexpr uint32_t kDiagTs = 8192, kDiagEvery = 4, kDiagFrames = 30;
struct DiagRec { uint64_t vs, fs; uint32_t tgt, ic, flags; };
std::vector<DiagRec> g_drec[kSlots];
DkMemBlock g_dts[kSlots] = {};
bool g_dcap[kSlots] = {};
uint32_t g_dcount = 0;
std::unordered_map<const DkShader *, uint64_t> g_sh_hash;
struct DAcc { uint64_t ns = 0, tris = 0; uint32_t n = 0, flags = 0, maxtex = 0; };
struct DKey {
    uint32_t tgt; uint64_t vs, fs;
    bool operator<(const DKey &o) const { return tgt != o.tgt ? tgt < o.tgt : vs != o.vs ? vs < o.vs : fs < o.fs; }
};
std::map<DKey, DAcc> g_dacc;
std::map<uint32_t, std::pair<uint64_t, uint64_t>> g_dtgt; // target -> (ns drawing, ns between draws)
uint64_t g_d_draw = 0, g_d_gap = 0, g_d_tris = 0, g_d_slot_ns = 0;
uint32_t g_d_frames = 0, g_d_draws = 0;
// for the bottleneck line (every slot that presents, not only the sampled ones)
uint64_t g_d_wait = 0, g_d_gpu = 0, g_d_t0 = 0;
uint32_t g_d_all = 0;

void add_mem(void *which, DkCmdBuf cb, size_t min_req) {
    // The slot's own memory goes in whole at slot_begin; only what exceeds it arrives here (freed when the slot
    // volta).
    Slot &s = g_slots[g_si];
    const uint32_t sz = std::max<uint32_t>(kCmdChunk * 4, ((uint32_t)min_req + 0xFFFF) & ~0xFFFFu);
    DKT("extra command memory (%s) %u KB, asked %u", which ? "upload" : "drawing", sz >> 10, (unsigned)min_req);
    const vt::spike::Timer spent(vt::spike::image);
    DkMemBlock mb = mem_block(sz, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuUncached);
    s.extra.push_back(mb);
    dkCmdBufAddMemory(cb, mb, 0, sz);
}

// State already recorded in the current list (no repeated binds).
struct Bound {
    bool valid = false;
    const void *target = nullptr;
    const DkShader *vs = nullptr, *fs = nullptr;
    uint32_t cs = 0, cw = 0, cull = UINT32_MAX;
    DkBlendState bs{};
    DkDepthStencilState ds{};
    uint8_t sten[6] = {};
    DkViewport vp{};
    int flip = -1; // viewport swizzle: bit 0 = Y negated, bit 1 = X negated
    DkResHandle tex[16] = {};
    bool tex_ok = false;
    DkVtxAttribState va[32] = {};
    DkVtxBufferState vbs[16] = {};
    uint32_t nloc = UINT32_MAX, na = UINT32_MAX;
};
Bound g_b;

void list_start() {
    // The CPU wrote to the ring, the descriptors and the code behind the GPU's L2: everything is invalidated at the start of a list.
    dkCmdBufBarrier(g_cmd, DkBarrier_None,
                    DkInvalidateFlags_Image | DkInvalidateFlags_Shader | DkInvalidateFlags_Descriptors | DkInvalidateFlags_L2Cache);
    if (g_tile) {
        dkCmdBufSetTileSize(g_cmd, g_tile, g_tile);
        dkCmdBufTiledCacheOp(g_cmd, DkTiledCacheOp_Enable);
    }
    dkCmdBufBindImageDescriptorSet(g_cmd, g_img_desc_gpu, kMaxImgDesc);
    dkCmdBufBindSamplerDescriptorSet(g_cmd, g_smp_desc_gpu, kMaxSmpDesc);
    DkRasterizerState rs;
    dkRasterizerStateDefaults(&rs);
    rs.cullMode = DkFace_None;
    rs.frontFace = DkFrontFace_CW;
    dkCmdBufBindRasterizerState(g_cmd, &rs);
    g_b = Bound{};
}

void barrier(DkBarrier b, uint32_t inv) {
    if (g_tile) dkCmdBufTiledCacheOp(g_cmd, DkTiledCacheOp_Flush);
    dkCmdBufBarrier(g_cmd, b, inv);
}
void mark(uint32_t key) {
    if (!g_open) return;
    uint32_t &n = g_nmarks[g_si];
    if (n >= kMarks) return;
    g_mark_key[g_si][n] = key;
    dkCmdBufReportCounter(g_cmd, DkCounter_Timestamp, dkMemBlockGetGpuAddr(g_slots[g_si].ts) + 48 + 16 * n);
    n++;
}

void diag_report() {
    const uint64_t now = now_ns();
    const double wall = g_d_t0 && g_d_all ? (now - g_d_t0) / 1e6 / g_d_all : 0;
    const double F = g_d_frames ? g_d_frames : 1, A = g_d_all ? g_d_all : 1;
    const double gpu = g_d_gpu / 1e6 / A, wait = g_d_wait / 1e6 / A;
    vt::logf("diag: ===== %u pictures sampled (of %u) =====", g_d_frames, g_d_all);
    vt::logf("diag: slot %.1f ms; GPU busy %.1f ms (%.0f%%); CPU waiting for the GPU %.1f ms -> held back by: %s", wall, gpu,
             wall > 0 ? 100.0 * gpu / wall : 0.0, wait,
             wall > 0 && gpu > 0.85 * wall ? "GPU" : wait > 0.25 * wall ? "GPU (the CPU waits for it)" : "CPU / the game's own pace");
    vt::logf("diag: a picture: %.0f draws, %.0f thousand triangles, drawing %.2f ms, between draws (clears, copies, changes of "
             "target) %.2f ms, the whole slot %.2f ms (with stamps)",
             g_d_draws / F, g_d_tris / 3e3 / F, g_d_draw / 1e6 / F, g_d_gap / 1e6 / F, g_d_slot_ns / 1e6 / F);
    for (auto &kv : g_dtgt)
        vt::logf("diag: target %ux%u: drawing %.2f ms, between draws %.2f ms", kv.first >> 16, kv.first & 0xffff,
                 kv.second.first / 1e6 / F, kv.second.second / 1e6 / F);
    std::vector<std::pair<uint64_t, const std::pair<const DKey, DAcc> *>> v;
    for (auto &kv : g_dacc) v.push_back({kv.second.ns, &kv});
    std::sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (size_t i = 0; i < v.size() && i < 25; i++) {
        const DKey &k = v[i].second->first;
        const DAcc &a = v[i].second->second;
        vt::logf("diag: #%-2u %5.2f ms %4.1f%% | %4.0f draws %6.1fk tri | %ux%u vs %016llx fs %016llx |%s%s%s tex %u",
                 (unsigned)i + 1, a.ns / 1e6 / F, g_d_draw ? 100.0 * a.ns / g_d_draw : 0.0, a.n / F, a.tris / 3e3 / F,
                 k.tgt >> 16, k.tgt & 0xffff, (unsigned long long)k.vs, (unsigned long long)k.fs, a.flags & 1 ? " blend" : "",
                 a.flags & 2 ? " zwrite" : "", a.flags & 4 ? " pbr" : "", a.maxtex);
    }
    g_dacc.clear(), g_dtgt.clear();
    g_d_draw = g_d_gap = g_d_tris = g_d_slot_ns = 0, g_d_frames = g_d_draws = 0;
    g_d_wait = g_d_gpu = 0, g_d_all = 0, g_d_t0 = now;
}

void diag_collect(Slot &s, const uint64_t *ts) {
    if (s.mid) {
        if (!g_d_t0) g_d_t0 = now_ns(), g_d_wait = 0;
        else g_d_all++, g_d_gpu += ts[3] > ts[1] ? dkTimestampToNs(ts[3] - ts[1]) : 0;
    }
    const uint32_t si = (uint32_t)(&s - g_slots);
    if (!g_dcap[si] || !s.mid || g_drec[si].empty()) return;
    const uint64_t *d = static_cast<const uint64_t *>(dkMemBlockGetCpuAddr(g_dts[si]));
    uint64_t prev = ts[1];
    for (size_t i = 0; i < g_drec[si].size(); i++) {
        const DiagRec &r = g_drec[si][i];
        const uint64_t b = d[4 * i + 1], e = d[4 * i + 3];
        if (b < prev || e < b) { prev = std::max(prev, e); continue; }
        const uint64_t dn = dkTimestampToNs(e - b), gn = dkTimestampToNs(b - prev);
        DAcc &a = g_dacc[DKey{r.tgt, r.vs, r.fs}];
        a.ns += dn, a.n++, a.tris += r.ic, a.flags |= r.flags & 0xff, a.maxtex = std::max(a.maxtex, r.flags >> 8);
        auto &t = g_dtgt[r.tgt];
        t.first += dn, t.second += gn;
        g_d_draw += dn, g_d_gap += gn, g_d_tris += r.ic, g_d_draws++;
        prev = e;
    }
    if (ts[5] > ts[1]) g_d_slot_ns += dkTimestampToNs(ts[5] - ts[1]);
    if (++g_d_frames >= kDiagFrames) diag_report();
}

void cq_sync();
bool slot_begin() {
    if (g_open) return true;
    Slot &s = g_slots[g_si];
    if (s.pending) {
        {
            Timer t(g_stats.wait_ns), t2(g_d_wait);
            dkFenceWait(&s.fence, -1);
        }
        s.pending = false;
        // the slot's GPU time (stamps at the start and at the end)
        const uint64_t *ts = static_cast<const uint64_t *>(dkMemBlockGetCpuAddr(s.ts));
        // the wait for the swapchain's image (vsync) sits in the queue between the stamps: it is not GPU work
        uint64_t wait_ns = 0;
        for (uint32_t p = 0; p < 2; p++)
            if (s.waits & (1u << p)) {
                const uint64_t a = ts[kWaitTs / 8 + 4 * p + 1], b = ts[kWaitTs / 8 + 4 * p + 3];
                if (b > a) wait_ns += dkTimestampToNs(b - a);
            }
        s.waits = 0;
        if (ts[3] > ts[1]) {
            const uint64_t all = dkTimestampToNs(ts[3] - ts[1]);
            g_stats.gpu_ns += all, g_fgb_acc += all > wait_ns ? all - wait_ns : 0;
        }
        if (s.mid && ts[5] >= ts[1] && ts[3] >= ts[5]) {
            uint64_t prev = ts[1], fg_ns = 0;
            uint32_t key = 0;
            for (uint32_t i = 0; i <= g_nmarks[g_si]; i++) {
                const uint64_t t = i < g_nmarks[g_si] ? ts[7 + 2 * i] : ts[5];
                if (t >= prev) {
                    PassAcc &a = g_pass[key];
                    a.ns += dkTimestampToNs(t - prev), a.n++;
                    if (key == 2) fg_ns += dkTimestampToNs(t - prev);
                }
                if (i < g_nmarks[g_si]) prev = t, key = g_mark_key[g_si][i];
            }
            const double tot = g_fgb_acc / 1e6, fgm = fg_ns / 1e6;
            g_fgb_acc = 0, g_fgb_last = tot;
            if (tot > 0 && tot < 200) g_fgb_tot = g_fgb_n++ ? g_fgb_tot * 0.9 + tot * 0.1 : tot;
            if (fgm > 0) g_fgb_fg = g_fgb_fg > 0 ? g_fgb_fg * 0.9 + fgm * 0.1 : fgm;
            g_gpu_draw_ns += dkTimestampToNs(ts[5] - ts[1]), g_gpu_all_ns += dkTimestampToNs(ts[3] - ts[1]);
            if (++g_gpu_frames == 600) {
                vt::logf("perf: GPU %.1f ms a picture, %.1f with the final pass",
                         g_gpu_draw_ns / 600e6, g_gpu_all_ns / 600e6);
                std::vector<std::pair<uint64_t, uint32_t>> v;
                for (auto &kv : g_pass) v.push_back({kv.second.ns, kv.first});
                std::sort(v.rbegin(), v.rend());
                char buf[512];
                int o = 0;
                for (size_t i = 0; i < v.size() && i < 8 && o < 400; i++) {
                    const uint32_t k = v[i].second;
                    const PassAcc &a = g_pass[k];
                    if (k == 0) o += snprintf(buf + o, sizeof buf - o, " start %.2f ms;", a.ns / 600e6);
                    else if (k == 1) o += snprintf(buf + o, sizeof buf - o, " copies %.2f ms (%.1fx);", a.ns / 600e6, a.n / 600.0);
                    else if (k == 2) o += snprintf(buf + o, sizeof buf - o, " other %.2f ms (%.1fx);", a.ns / 600e6, a.n / 600.0);
                    else o += snprintf(buf + o, sizeof buf - o, " %ux%u %.2f ms (%.1fx);", k >> 16, k & 0xffff, a.ns / 600e6, a.n / 600.0);
                }
                vt::logf("perf: GPU by target:%s", buf);
                g_pass.clear();
                g_gpu_draw_ns = g_gpu_all_ns = 0, g_gpu_frames = 0;
            }
        }
        if (g_diag) diag_collect(s, ts);
        s.mid = false;
    }
    g_nmarks[g_si] = 0;
    if (g_diag) {
        g_dcap[g_si] = g_dts[g_si] && (g_dcount++ % kDiagEvery) == 0;
        g_drec[g_si].clear();
    }
    for (DkMemBlock mb : s.extra) dkMemBlockDestroy(mb);
    s.extra.clear();
    g_ring_off = 0, g_ring_flushed = 0;
    // Clear only moves the pointer to the start of the current piece, which may belong to a slot the GPU still reads: this slot's
    // memory is handed over explicitly.
    dkCmdBufClear(g_cmd);
    dkCmdBufClear(g_up);
    dkCmdBufAddMemory(g_cmd, s.cmd, 0, kCmdMem);
    dkCmdBufAddMemory(g_up, s.up, 0, kCmdChunk * 4);
    s.cmd_used = kCmdMem, s.up_used = kCmdChunk * 4;
    g_up_any = false;
    g_open = true;
    list_start();
    dkCmdBufReportCounter(g_cmd, DkCounter_Timestamp, dkMemBlockGetGpuAddr(s.ts));
    return true;
}

// Submits what is recorded (texture uploads before the draws) without closing the slot.
void submit() {
    if (!g_open) return;
    cq_sync(); // the ring needs the guest copies before the cache is written back
    if (g_ring_off > g_ring_flushed) {
        dkMemBlockFlushCpuCache(g_slots[g_si].ring, g_ring_flushed, g_ring_off - g_ring_flushed);
        g_ring_flushed = g_ring_off;
    }
    if (g_up_any) {
        dkCmdBufBarrier(g_up, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache);
        dkQueueSubmitCommands(g_queue, dkCmdBufFinishList(g_up));
        g_up_any = false;
    }
    dkQueueSubmitCommands(g_queue, dkCmdBufFinishList(g_cmd));
    g_stats.submits++;
    list_start();
}

// Closes the slot: submits, signals the fence and moves to the other one (which waits for the GPU at its next slot_begin).
void slot_end() {
    if (!g_open) return;
    DKT("closes slot %u (ring %u KB, commands %u KB, upload %u KB, extra %u)", g_si, g_ring_off >> 10,
        g_slots[g_si].cmd_used >> 10, g_slots[g_si].up_used >> 10, (unsigned)g_slots[g_si].extra.size());
    Slot &s = g_slots[g_si];
    dkCmdBufReportCounter(g_cmd, DkCounter_Timestamp, dkMemBlockGetGpuAddr(s.ts) + 16);
    submit();
    dkQueueSignalFence(g_queue, &s.fence, true);
    dkQueueFlush(g_queue);
    s.pending = true;
    g_open = false;
    g_si = (g_si + 1) % kSlots;
}

// Makes sure of room in the current slot's ring (or closes the slot and opens the other).
bool reserve(uint32_t need) {
    if (need > kRing) return fail("a draw larger than the ring");
    if (!slot_begin()) return false;
    if (g_ring_off + need > kRing) {
        slot_end();
        if (!slot_begin()) return false;
    }
    return true;
}
uint32_t ring_put(const void *src, uint32_t size, uint32_t align) {
    g_ring_off = (g_ring_off + align - 1) & ~(align - 1);
    const uint32_t o = g_ring_off;
    if (src && size) std::memcpy(g_slots[g_si].ring_cpu + o, src, size);
    g_ring_off += size;
    return o;
}

// ---------------------------------------------------------------- copies of game memory on another thread
// Vertices, indices and uniforms in game memory (which stay as they are until the Vita's GPU would have finished the
// picture) only reserve room in the ring; another thread copies them while the game goes on. Submitting waits for that
// queue to be empty before writing back the cache. VITART_DK_ASYNC=0 copies on the spot.
struct CopyJob {
    uint8_t *dst;
    const void *src;
    uint32_t n;
};
constexpr uint32_t kCopyCap = 16384;
CopyJob *g_cq = nullptr;
bool g_cq_on = false;
std::atomic<uint32_t> g_cq_head{0}, g_cq_tail{0};
std::atomic<bool> g_cq_sleep{false};
std::mutex g_cq_m;
std::condition_variable g_cq_cv;
uint64_t g_cq_sync_ns = 0;
std::atomic<uint64_t> g_cq_rec_ns{0}; // time spent copying

void cq_worker() {
    uint32_t t = g_cq_tail.load();
    for (;;) {
        uint32_t h = g_cq_head.load(std::memory_order_acquire);
        if (h == t) {
            // empty: a short active wait (the next draw is tens of microseconds away), then sleep
            const uint64_t until = armGetSystemTick() + armNsToTicks(60000);
            while ((h = g_cq_head.load(std::memory_order_acquire)) == t && armGetSystemTick() < until) {
            }
            if (h == t) {
                std::unique_lock<std::mutex> lk(g_cq_m);
                g_cq_sleep.store(true);
                while ((h = g_cq_head.load()) == t) g_cq_cv.wait(lk);
                g_cq_sleep.store(false);
            }
        }
        const uint64_t t0 = armGetSystemTick();
        while (t != h) {
            const CopyJob &j = g_cq[t % kCopyCap];
            std::memcpy(j.dst, j.src, j.n);
            g_cq_tail.store(++t, std::memory_order_release);
            if (t == h) h = g_cq_head.load(std::memory_order_acquire);
        }
        g_cq_rec_ns += armTicksToNs(armGetSystemTick() - t0);
    }
}
void cq_wake() {
    if (!g_cq_sleep.load()) return;
    std::lock_guard<std::mutex> lk(g_cq_m);
    g_cq_cv.notify_one();
}
// Waits until the copying thread has done everything asked so far.
void cq_sync() {
    if (!g_cq_on) return;
    const uint32_t h = g_cq_head.load(std::memory_order_relaxed);
    if (g_cq_tail.load(std::memory_order_acquire) == h) return;
    Timer t(g_cq_sync_ns);
    cq_wake();
    while (g_cq_tail.load(std::memory_order_acquire) != h) {
        cq_wake();
        svcSleepThread(0); // gives the core away (the copying runs on another)
    }
}
void cq_start() {
    const char *e = getenv("VITART_DK_ASYNC");
    if (e && *e == '0') {
        vt::logf("dk: game memory copied on the drawing thread (VITART_DK_ASYNC=0)");
        return;
    }
    g_cq = new CopyJob[kCopyCap];
    g_cq_on = true;
    vt::spawn_detached(cq_worker, "copia dk");
    vt::logf("dk: game memory copied on a thread of its own");
}
// Like ring_put, for game memory: reserves, and the copy goes to the queue (small ones are done on the spot).
uint32_t ring_put_g(const void *src, uint32_t size, uint32_t align, bool guest) {
    if (!guest || !g_cq_on || !src || size < 256) return ring_put(src, size, align);
    g_ring_off = (g_ring_off + align - 1) & ~(align - 1);
    const uint32_t o = g_ring_off;
    const uint32_t h = g_cq_head.load(std::memory_order_relaxed);
    if (h - g_cq_tail.load(std::memory_order_acquire) >= kCopyCap) cq_sync();
    g_cq[h % kCopyCap] = {g_slots[g_si].ring_cpu + o, src, size};
    g_cq_head.store(h + 1, std::memory_order_release);
    if (g_cq_sleep.load() && h + 1 - g_cq_tail.load(std::memory_order_relaxed) >= 4) cq_wake();
    g_ring_off += size;
    return o;
}
DkGpuAddr ring_gpu(uint32_t off) { return g_slots[g_si].ring_gpu + off; }

// ---------------------------------------------------------------- shaders (shaders_dk.pak)
struct PakEnt {
    uint64_t key; // FNV-1a of the GXP
    uint32_t off, size, sampled, zero;
};
std::vector<uint8_t> g_pak; // the whole shaders.pak: no SD read while playing
const PakEnt *g_pak_idx = nullptr;
uint32_t g_pak_n = 0;
DkMemBlock g_code = nullptr;
uint32_t g_code_off = 0;
constexpr uint32_t kCode = 64u << 20;
struct ShaderRef {
    const uint32_t *code = nullptr;
    uint32_t size = 0;
    uint32_t head[8] = {}; // the first 32 bytes of the code: tell a reused pointer without hashing
    DkShader *sh = nullptr;
};
std::unordered_map<const uint32_t *, ShaderRef> g_by_ptr;
std::unordered_map<uint64_t, DkShader *> g_by_key;

bool pak_open() {
    static bool done = false, ok = false;
    if (done) return ok;
    done = true;
    const char *d = getenv("VITART_SPV_DIR");
    const std::string path = std::string(d ? d : ".") + "/shaders.pak";
    std::FILE *f = std::fopen(path.c_str(), "rb");
    if (!f) return fail("shaders.pak not found");
    std::fseek(f, 0, SEEK_END);
    const long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    g_pak.resize(n > 0 ? n : 0);
    const bool rd = n > 16 && std::fread(g_pak.data(), 1, n, f) == (size_t)n;
    std::fclose(f);
    if (!rd || std::memcmp(g_pak.data(), "GOWSW2PK", 8)) return fail("shaders.pak is damaged");
    std::memcpy(&g_pak_n, &g_pak[8], 4);
    if (16 + (uint64_t)g_pak_n * sizeof(PakEnt) > (uint64_t)n) return fail("shaders.pak is cut short");
    g_pak_idx = reinterpret_cast<const PakEnt *>(&g_pak[16]);
    vt::logf("dk: shaders.pak: %u programs, %ld KB", g_pak_n, n >> 10);
    return ok = true;
}
const PakEnt *pak_find(uint64_t key) {
    const PakEnt *e = std::lower_bound(g_pak_idx, g_pak_idx + g_pak_n, key, [](const PakEnt &a, uint64_t k) { return a.key < k; });
    return e != g_pak_idx + g_pak_n && e->key == key && (uint64_t)e->off + e->size <= g_pak.size() ? e : nullptr;
}

DkShader *shader_from_dksh(const uint8_t *buf, size_t n) {
    uint32_t hdr[6];
    if (n < sizeof hdr) return nullptr;
    std::memcpy(hdr, buf, sizeof hdr);
    const uint32_t csz = hdr[2], code_sz = hdr[3];
    if (hdr[0] != 0x48534B44 || csz + code_sz > n || g_code_off + code_sz + DK_SHADER_CODE_UNUSABLE_SIZE > kCode) return nullptr;
    std::memcpy(static_cast<uint8_t *>(dkMemBlockGetCpuAddr(g_code)) + g_code_off, buf + csz, code_sz);
    DkShaderMaker sm;
    dkShaderMakerDefaults(&sm, g_code, g_code_off);
    sm.control = buf;
    sm.programId = 0;
    DkShader *res = new DkShader;
    dkShaderInitialize(res, &sm);
    g_code_off = (g_code_off + code_sz + DK_SHADER_CODE_ALIGNMENT - 1) & ~(DK_SHADER_CODE_ALIGNMENT - 1);
    return res;
}
DkShader *shader_load(uint64_t key) {
    auto it = g_by_key.find(key);
    if (it != g_by_key.end()) return it->second;
    const PakEnt *e = pak_find(key);
    static std::unordered_map<uint32_t, DkShader *> by_off; // the pak holds each different program once
    DkShader *res = nullptr;
    if (e) {
        DkShader *&o = by_off[e->off];
        if (!o) o = shader_from_dksh(&g_pak[e->off], e->size);
        res = o;
    }
    if (e && !res) vt::logf("dk: shader %016llx does not load", (unsigned long long)key);
    DKT("shader %016llx -> %p (code at %u)", (unsigned long long)key, (void *)res, g_code_off);
    if (!res) vt::logf("dk: shader %016llx missing in shaders.pak", (unsigned long long)key);
    return g_by_key[key] = res;
}

DkShader *shader_for(const uint32_t *code, uint32_t size) {
    // The code comes from hle_gxm (alive as long as the program); the pointer is the quick key, checked by size
    // e pelos primeiros 32 bytes (um ponteiro reaproveitado por outro programa refaz o hash inteiro). Um cache de
    // entries in front avoids the unordered_map for draws in a row with the same programs.
    static ShaderRef *recent[4] = {};
    static unsigned rr = 0;
    const uint32_t hn = std::min<uint32_t>(size, 32);
    for (ShaderRef *r : recent)
        if (r && r->code == code && r->size == size && !std::memcmp(r->head, code, hn)) return r->sh;
    ShaderRef &r = g_by_ptr[code];
    recent[rr++ & 3] = &r;
    if (r.code == code && r.size == size && !std::memcmp(r.head, code, hn)) return r.sh;
    r.code = code, r.size = size;
    std::memset(r.head, 0, sizeof r.head);
    std::memcpy(r.head, code, hn);
    r.sh = shader_load((uint64_t)code[2] << 32 | code[1]); // {tag, hash low, hash high, units}: hle_gxm.cpp spv_of
    return r.sh;
}

// ---------------------------------------------------------------- targets
constexpr DkImageFormat kColor = DkImageFormat_RGBA8_Unorm;
DkImageFormat kDepth = DkImageFormat_Z24S8;
float g_scale = 1080.f / 408.f; // the game renders 720x408
uint32_t g_cull = getenv("CULL") ? atoi(getenv("CULL")) : 0;
bool g_picdiag = false, g_zcull = false; // dk_picdiag=1, dk_zcull=1
uint32_t g_comp = DkImageFlags_HwCompression;
uint32_t g_res = 0; // Resolution option (1 Auto)
constexpr float kAutoH[] = {1440, 1296, 1152, 1080, 972, 900, 810, 720}; // picture heights Auto chooses from
constexpr uint32_t kAutoN = sizeof kAutoH / sizeof kAutoH[0], kAutoStart = 3;
bool g_auto_reset = false;
uint32_t g_auto = kAutoStart, g_auto_skip = 0; // current one; GPU times to ignore after a change (older pictures)
bool g_height_fixed = false;                         // dk_height= in the options file
std::atomic<uint32_t> g_interval{1};
uint32_t g_interval_set = 0;
uint32_t scaled(uint32_t g, float s) {
    const uint32_t v = (uint32_t)(g * s + 0.5f);
    return v ? v : 1;
}
struct Target {
    Img color, depth, snap;
    uint32_t gw = 0, gh = 0;
    uint64_t cena = 0, snap_cena = UINT64_MAX;
    bool le_a_si = false;
    struct Set { Img color, depth, snap; };
    std::map<uint32_t, Set> other; // by width: the images of the other sizes, kept for the next change
};
std::map<uint32_t, Target> g_targets;
std::map<uint32_t, uint32_t> g_depth_owner;

void cull_none(DkCmdBuf c) { // for the renderer's own full-screen triangles
    if (!g_cull) return;
    DkRasterizerState rs;
    dkRasterizerStateDefaults(&rs);
    rs.cullMode = DkFace_None, rs.frontFace = DkFrontFace_CW;
    dkCmdBufBindRasterizerState(c, &rs);
}
void bind_target(Target &t) {
    if (g_b.target == &t) return;
    // what was drawn to the previous target may be read as a texture from here on
    if (g_b.target) barrier(DkBarrier_Fragments, DkInvalidateFlags_Image);
    DkImageView cv, dv;
    dkImageViewDefaults(&cv, &t.color.im);
    dkImageViewDefaults(&dv, &t.depth.im);
    const DkImageView *cvs[1] = {&cv};
    dkCmdBufBindRenderTarget(g_cmd, cvs[0], &dv);
    const DkScissor sc{0, 0, t.color.w, t.color.h};
    dkCmdBufSetScissors(g_cmd, 0, &sc, 1);
    g_b.target = &t;
    g_cur_key = t.color.w << 16 | t.color.h;
    mark(g_cur_key);
}

bool get_target(uint32_t addr, uint32_t gw, uint32_t gh, Target *&out) {
    auto it = g_targets.find(addr);
    if (it != g_targets.end()) {
        out = &it->second;
        return true;
    }
    DKT("new target %08x %ux%u", addr, gw, gh);
    Target &t = g_targets[addr];
    t.gw = gw, t.gh = gh;
    const uint32_t w = scaled(gw, g_scale), h = scaled(gh, g_scale);
    Timer tm(g_stats.alloc_ns);
    // hardware compression for targets: less memory traffic for colour and depth (the GPU decompresses by itself when
    // sampling and in 2D engine copies)
    if (!img_make(t.color, w, h, kColor, DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine | g_comp) ||
        !img_make(t.depth, w, h, kDepth, DkImageFlags_UsageRender)) {
        g_targets.erase(addr);
        return false;
    }
    // first state: colour 0, depth 1 (the game clears with draws of its own)
    bind_target(t);
    dkCmdBufClearColorFloat(g_cmd, 0, DkColorMask_RGBA, 0, 0, 0, 0);
    dkCmdBufClearDepthStencil(g_cmd, true, 1.0f, 0xFF, 0);
    out = &t;
    return true;
}

// Copy of a colour target into another image (2D engine), outside fragment order.
void copy_color(Img &src, Img &dst) {
    DKT("  target copy %ux%u", src.w, src.h);
    barrier(DkBarrier_Full, 0);
    DkImageView sv, dv;
    dkImageViewDefaults(&sv, &src.im);
    dkImageViewDefaults(&dv, &dst.im);
    const DkImageRect r{0, 0, 0, src.w, src.h, 1};
    mark(1);
    dkCmdBufCopyImage(g_cmd, &sv, &r, &dv, &r, 0);
    barrier(DkBarrier_Full, DkInvalidateFlags_Image); // the 2D engine writes through the L2: only the textures
    if (g_b.target) mark(g_cur_key);
    g_stats.snapshots++;
}
// The same copy in 3D: a full-screen triangle with texelFetch. The 2D engine does about 2 pixels per clock; the 3D path writes
// through the ROPs with compression. dk_blit3d=0 goes back to the 2D engine.
DkShader *g_blit_vs = nullptr, *g_blit_fs = nullptr;
bool g_blit3d = true;
void blit_color(Img &src, Img &dst) {
    DKT("  3D target copy %ux%u", src.w, src.h);
    barrier(DkBarrier_Fragments, DkInvalidateFlags_Image);
    mark(1);
    DkCmdBuf c = g_cmd;
    DkImageView dv;
    dkImageViewDefaults(&dv, &dst.im);
    dkCmdBufBindRenderTarget(c, &dv, nullptr);
    const DkViewport vp{0, 0, (float)dst.w, (float)dst.h, 0, 1};
    dkCmdBufSetViewports(c, 0, &vp, 1);
    const DkViewportSwizzle sw{DkSwizzle_PositiveX, DkSwizzle_PositiveY, DkSwizzle_PositiveZ, DkSwizzle_PositiveW};
    dkCmdBufSetViewportSwizzles(c, 0, &sw, 1);
    const DkScissor sc{0, 0, dst.w, dst.h};
    dkCmdBufSetScissors(c, 0, &sc, 1);
    cull_none(c);
    const DkShader *sh[2] = {g_blit_vs, g_blit_fs};
    dkCmdBufBindShaders(c, DkStageFlag_GraphicsMask, sh, 2);
    DkColorState cs;
    dkColorStateDefaults(&cs);
    dkColorStateSetBlendEnable(&cs, 0, false);
    dkCmdBufBindColorState(c, &cs);
    DkColorWriteState cw;
    dkColorWriteStateDefaults(&cw);
    dkColorWriteStateSetMask(&cw, 0, DkColorMask_RGBA);
    dkCmdBufBindColorWriteState(c, &cw);
    DkDepthStencilState ds;
    dkDepthStencilStateDefaults(&ds);
    ds.depthTestEnable = 0, ds.depthWriteEnable = 0, ds.stencilTestEnable = 0;
    dkCmdBufBindDepthStencilState(c, &ds);
    const DkResHandle h = dkMakeTextureHandle(src.desc, 0);
    dkCmdBufBindTextures(c, DkStage_Fragment, 0, &h, 1);
    dkCmdBufBindVtxAttribState(c, nullptr, 0);
    dkCmdBufBindVtxBufferState(c, nullptr, 0);
    dkCmdBufDraw(c, DkPrimitive_Triangles, 3, 1, 0, 0);
    barrier(DkBarrier_Fragments, DkInvalidateFlags_Image);
    g_b = Bound{}; // all state recorded again at the next draw (and the target bound again by bind_target)
    g_stats.snapshots++;
}

// ---------------------------------------------------------------- the final pass
// Graphics options (set_gfx): FXAA at the internal height, bilinear or FSR 1.0 (EASU) scaling, RCAS sharpness, colour
// (brightness, saturation, vibrance) and dither, in 3D passes onto the screen's image. With everything at its default it is
// the plain copy. Shaders in dksl/.
DkShader *g_fxaa_fs = nullptr, *g_easu_fs = nullptr, *g_post_fs = nullptr, *g_nv12_fs = nullptr, *g_scale_fs = nullptr;
// values in the order of kGfx* (gxm_api.inc); brightness and saturation 4 = neutral
std::atomic<uint32_t> g_gfx[kGfxCount] = {0, 0, 0, 1, 4, 4, 0, 0};
Img g_aa, g_easu; // output of FXAA (the source's size) and of EASU (the size on the screen)
// FSR diagnostics: when turned on, reads the source, EASU's output and the screen of one picture and logs them
std::atomic<int> g_fsr_diag{0};
const Img *g_fsr_src = nullptr;
char g_fsr_info[160];
const Img *g_fsr_cur = nullptr;
uint32_t g_fsr_smp = 0;
float g_fsr_ub[12];
bool post_on() {
    if (!g_blit_vs || !g_post_fs) return false;
    return true;
    return g_gfx[kGfxAA] || g_gfx[kGfxUpscale] || g_gfx[kGfxSharp] || g_gfx[kGfxGamma] != 4 || g_gfx[kGfxSat] != 4 ||
           g_gfx[kGfxVibrance] || g_gfx[kGfxDither];
}
bool post_img(Img &im, uint32_t w, uint32_t h) {
    if (im.ok && im.w == w && im.h == h) return true;
    img_free(im);
    if (!img_make(im, w, h, kColor, DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine)) return false;
    dkCmdBufBarrier(g_cmd, DkBarrier_None, DkInvalidateFlags_Descriptors);
    return true;
}
// Full-screen triangle on the rectangle (x, y, w, h) of dv, reading src (sampler smp) with the uniform block ub.
void post_pass(const DkImageView &dv, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const DkShader *fs, const Img &src,
               uint32_t smp, const float *ub, uint32_t n_floats) {
    barrier(DkBarrier_Fragments, DkInvalidateFlags_Image);
    DkCmdBuf c = g_cmd;
    dkCmdBufBindRenderTarget(c, &dv, nullptr);
    const DkViewport vp{(float)x, (float)y, (float)w, (float)h, 0, 1};
    dkCmdBufSetViewports(c, 0, &vp, 1);
    const DkViewportSwizzle sw{DkSwizzle_PositiveX, DkSwizzle_PositiveY, DkSwizzle_PositiveZ, DkSwizzle_PositiveW};
    dkCmdBufSetViewportSwizzles(c, 0, &sw, 1);
    const DkScissor sc{x, y, w, h};
    dkCmdBufSetScissors(c, 0, &sc, 1);
    cull_none(c);
    const DkShader *sh[2] = {g_blit_vs, fs};
    dkCmdBufBindShaders(c, DkStageFlag_GraphicsMask, sh, 2);
    DkColorState cs;
    dkColorStateDefaults(&cs);
    dkColorStateSetBlendEnable(&cs, 0, false);
    dkCmdBufBindColorState(c, &cs);
    DkColorWriteState cw;
    dkColorWriteStateDefaults(&cw);
    dkColorWriteStateSetMask(&cw, 0, DkColorMask_RGBA);
    dkCmdBufBindColorWriteState(c, &cw);
    DkDepthStencilState ds;
    dkDepthStencilStateDefaults(&ds);
    ds.depthTestEnable = 0, ds.depthWriteEnable = 0, ds.stencilTestEnable = 0;
    dkCmdBufBindDepthStencilState(c, &ds);
    const uint32_t off = ring_put(ub, n_floats * 4, 256);
    dkCmdBufBindUniformBuffer(c, DkStage_Fragment, 0, ring_gpu(off), (n_floats * 4 + 255) & ~255u);
    const DkResHandle th = dkMakeTextureHandle(src.desc, smp);
    dkCmdBufBindTextures(c, DkStage_Fragment, 0, &th, 1);
    dkCmdBufBindVtxAttribState(c, nullptr, 0);
    dkCmdBufBindVtxBufferState(c, nullptr, 0);
    dkCmdBufDraw(c, DkPrimitive_Triangles, 3, 1, 0, 0);
    g_b = Bound{};
}
// The game's picture (area ex,ey .. w-ex,h-ey) on the rectangle (dx, dy, dw, dh) of the screen dv, with the graphics options.
// false: something was missing (memory), and the caller does the 2D engine copy.
bool post_present(Img &src, uint32_t ex, uint32_t ey, const DkImageView &dv, uint32_t dx, uint32_t dy, uint32_t dw, uint32_t dh) {
    const uint32_t lin = sampler_idx(true, true, 2, 2, false, false, 31), pnt = sampler_idx(false, false, 2, 2, false, false, 31);
    const Img *cur = &src;
    if (g_gfx[kGfxAA] && g_fxaa_fs) {
        if (!post_img(g_aa, src.w, src.h)) return false;
        DkImageView av;
        dkImageViewDefaults(&av, &g_aa.im);
        const float ub[4] = {1.f / src.w, 1.f / src.h, 0, 0};
        post_pass(av, 0, 0, src.w, src.h, g_fxaa_fs, src, lin, ub, 4);
        cur = &g_aa;
    }
    const float uw = src.w - 2.f * ex, uh = src.h - 2.f * ey;
    bool full = false; // the final pass's source already has the size of the screen's rectangle
    // EASU only enlarges: with a picture larger than the screen it does not help, and the reduction stays bilinear.
    // Nearly 1x neither: a 12-sample pass over the whole screen for a gain nobody sees; only the final pass's RCAS
    // remains then.
    if (g_gfx[kGfxUpscale] && g_easu_fs && (dw > uw * 1.05f || dh > uh * 1.05f)) {
        if (!post_img(g_easu, dw, dh)) return false;
        DkImageView uv;
        dkImageViewDefaults(&uv, &g_easu.im);
        const float ub[12] = {(float)ex, (float)ey, uw, uh, (float)dw, (float)dh, 1.f / cur->w, 1.f / cur->h, 0, 0, 0, 0};
        std::memcpy(g_fsr_ub, ub, sizeof ub), g_fsr_cur = cur, g_fsr_smp = lin;
        post_pass(uv, 0, 0, dw, dh, g_easu_fs, *cur, lin, ub, 12); // sampled at the texel's centre: linear = point
        cur = &g_easu, full = true;
    }
    g_fsr_src = &src;
    std::snprintf(g_fsr_info, sizeof g_fsr_info, "fonte %ux%u borda %u,%u -> %ux%u em %u,%u, easu %s, aa %u, smp lin %u pnt %u",
                  src.w, src.h, ex, ey, dw, dh, dx, dy, full ? "yes" : "no", (unsigned)g_gfx[kGfxAA], lin, pnt);
    // FSR 1.0 is EASU + RCAS: with FSR on and sharpness Off, AMD's default sharpness is used (0.2 stop = level 9).
    // Without it, near 1x FSR changed nothing in the picture.
    const uint32_t sh_v = g_gfx[kGfxSharp], sh = sh_v ? sh_v : g_gfx[kGfxUpscale] ? 9u : 0u;
    const float k = sh ? std::exp2(-2.f * (1.f - sh / 10.f)) : 0.f; // sharpness 1..10 -> 2..0 stops of RCAS
    const float gam = 1.f - 0.07f * ((float)g_gfx[kGfxGamma] - 4.f); // brilho: expoente < 1 clareia
    const float sat = 0.6f + 0.1f * (float)g_gfx[kGfxSat];
    const float vib = g_gfx[kGfxVibrance] * 0.25f;
    const float ub[16] = {(float)dx, (float)dy, 1.f / dw, 1.f / dh,
                          full ? 0.f : ex / (float)src.w, full ? 0.f : ey / (float)src.h, full ? 1.f : uw / src.w, full ? 1.f : uh / src.h,
                          full ? 1.f : 0.f, k, gam, sat,
                          vib, g_gfx[kGfxDither] ? 1.f : 0.f, 0, 0};
    post_pass(dv, dx, dy, dw, dh, g_post_fs, *cur, lin, ub, 16);
    barrier(DkBarrier_Fragments, 0);
    return true;
}

bool snap_own(Target &t) {
    if (t.snap_cena == t.cena) return true;
    const bool b3 = g_blit3d && g_blit_vs && g_blit_fs;
    if (!t.snap.ok &&
        !img_make(t.snap, t.color.w, t.color.h, kColor,
                  b3 ? DkImageFlags_UsageRender | g_comp | DkImageFlags_Usage2DEngine : DkImageFlags_Usage2DEngine))
        return false;
    if (b3) blit_color(t.color, t.snap);
    else copy_color(t.color, t.snap);
    t.snap_cena = t.cena;
    return true;
}

void destroy_targets() {
    for (auto &kv : g_targets) {
        img_free(kv.second.color), img_free(kv.second.depth), img_free(kv.second.snap);
        for (auto &o : kv.second.other) img_free(o.second.color), img_free(o.second.depth), img_free(o.second.snap);
    }
    g_targets.clear();
    g_depth_owner.clear();
    g_b = Bound{};
}

// ---------------------------------------------------------------- texturas
struct Tex {
    Img img;
    uint64_t used = 0, born = 0;
    bool video = false;
};
std::unordered_map<uint64_t, Tex> g_textures;
uint64_t g_frame_no = 0;
Img g_white;

__attribute__((optimize("O3"))) void mip_row(const uint8_t *__restrict a, const uint8_t *__restrict b, uint8_t *__restrict o, uint32_t n) {
    for (uint32_t x = 0; x < n; x++, a += 8, b += 8, o += 4)
        for (int c = 0; c < 4; c++) o[c] = (uint8_t)((a[c] + a[c + 4] + b[c] + b[c + 4] + 2) >> 2);
}
void mip_down(const uint8_t *s, uint32_t w, uint32_t h, std::vector<uint8_t> &d, uint32_t &nw, uint32_t &nh) {
    nw = std::max(1u, w / 2), nh = std::max(1u, h / 2);
    d.resize((size_t)nw * nh * 4);
    if (!(w & 1) && !(h & 1)) { // the usual case, written so that the compiler vectorises it
        for (uint32_t y = 0; y < nh; y++) mip_row(s + (size_t)2 * y * w * 4, s + (size_t)(2 * y + 1) * w * 4, &d[(size_t)y * nw * 4], nw);
        return;
    }
    for (uint32_t y = 0; y < nh; y++)
        for (uint32_t x = 0; x < nw; x++) {
            const uint32_t x0 = std::min(2 * x, w - 1), x1 = std::min(2 * x + 1, w - 1);
            const uint32_t y0 = std::min(2 * y, h - 1), y1 = std::min(2 * y + 1, h - 1);
            for (int c = 0; c < 4; c++)
                d[((size_t)y * nw + x) * 4 + c] =
                    (uint8_t)((s[((size_t)y0 * w + x0) * 4 + c] + s[((size_t)y0 * w + x1) * 4 + c] + s[((size_t)y1 * w + x0) * 4 + c] +
                               s[((size_t)y1 * w + x1) * 4 + c] + 2) >> 2);
        }
}

// Upload in the upload list (before the slot's draws). The caller has already reserved ring room.
void upload_level(Img &im, uint32_t level, const uint8_t *px, uint32_t w, uint32_t h) {
    const uint32_t off = ring_put(px, w * h * 4, 256);
    DkImageView v;
    dkImageViewDefaults(&v, &im.im);
    v.mipLevelOffset = (uint8_t)level, v.mipLevelCount = 1;
    const DkCopyBuf src{ring_gpu(off), 0, 0};
    const DkImageRect r{0, 0, 0, w, h, 1};
    dkCmdBufCopyBufferToImage(g_up, &src, &v, &r, 0);
    g_up_any = true;
}

bool upload_texture(Img &im, uint32_t w, uint32_t h, const uint8_t *rgba, bool mipped) {
    DKT("textura %ux%u mip %d", w, h, (int)mipped);
    uint32_t mips = 1;
    if (mipped)
        while ((w | h) >> mips) mips++;
    {
        Timer t(g_stats.alloc_ns);
        if (!img_make(im, w, h, kColor, DkImageFlags_Usage2DEngine, mips)) return false;
    }
    upload_level(im, 0, rgba, w, h);
    std::vector<uint8_t> a, b;
    const uint8_t *cur = rgba;
    uint32_t cw = w, ch = h;
    for (uint32_t l = 1; l < mips; l++) {
        uint32_t nw, nh;
        mip_down(cur, cw, ch, a, nw, nh);
        upload_level(im, l, a.data(), nw, nh);
        std::swap(a, b);
        cur = b.data(), cw = nw, ch = nh;
    }
    g_stats.uploads++;
    return true;
}

// Textures not used for a long time leave (the GPU was done with them hundreds of pictures ago).
// Textures of a single picture (movie frames, contents that change every picture) leave soon: without this a movie makes
// three new textures per picture and memory runs out in minutes.
void evict_textures() {
    if (g_frame_no % (g_textures.size() > 1500 ? 16 : 4)) return;
    // while there is room nothing leaves: coming back to a place would upload it all again, in one picture
    const bool full = g_frame_no % 600 == 0 && (g_img_heap.used > (480ull << 20) || g_img_desc_free.size() < 4096);
    for (auto it = g_textures.begin(); it != g_textures.end();)
        if (g_frame_no - it->second.used > (it->second.video ? 4u : it->second.used - it->second.born <= 2 ? 60u : full ? 1800u : UINT64_MAX)) {
            img_free(it->second.img);
            it = g_textures.erase(it);
        } else {
            ++it;
        }
}

// ---------------------------------------------------------------- swapchain
constexpr uint32_t kSwapImages = 3;
DkMemBlock g_swap_mem = nullptr;
DkImage g_swap_img[kSwapImages];
DkSwapchain g_swap = nullptr;
uint32_t g_sw = 1280, g_sh = 720;
bool g_vsync = true, g_vsync_dirty = false;

void destroy_swapchain() {
    if (!g_swap) return;
    dkQueueWaitIdle(g_queue);
    dkSwapchainDestroy(g_swap);
    dkMemBlockDestroy(g_swap_mem);
    g_swap = nullptr, g_swap_mem = nullptr;
}

bool create_swapchain() {
    destroy_swapchain();
    int x, y, w, h;
    if (win::rect(x, y, w, h)) g_sw = (uint32_t)w, g_sh = (uint32_t)h;
    DkImageLayoutMaker lm;
    dkImageLayoutMakerDefaults(&lm, g_dev);
    lm.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent | DkImageFlags_Usage2DEngine;
    lm.format = DkImageFormat_RGBA8_Unorm;
    lm.dimensions[0] = g_sw, lm.dimensions[1] = g_sh;
    DkImageLayout lay;
    dkImageLayoutInitialize(&lay, &lm);
    const uint32_t align = dkImageLayoutGetAlignment(&lay);
    const uint32_t sz = ((uint32_t)dkImageLayoutGetSize(&lay) + align - 1) & ~(align - 1);
    g_swap_mem = mem_block(sz * kSwapImages, DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image);
    if (!g_swap_mem) return fail("no memory for the swapchain");
    const DkImage *ptrs[kSwapImages];
    for (uint32_t i = 0; i < kSwapImages; i++) {
        dkImageInitialize(&g_swap_img[i], &lay, g_swap_mem, i * sz);
        ptrs[i] = &g_swap_img[i];
    }
    DkSwapchainMaker sm;
    dkSwapchainMakerDefaults(&sm, g_dev, win::hwnd(), ptrs, kSwapImages);
    g_swap = dkSwapchainCreate(&sm);
    if (!g_swap) return fail("dkSwapchainCreate failed");
    dkSwapchainSetSwapInterval(g_swap, g_vsync ? 1 : 0);
    vt::logf("dk: swapchain %ux%u", g_sw, g_sh);
    return true;
}

// A BGRA picture from the CPU on a rectangle of the swapchain's image (RGBA): R and B swapped on the way to the ring.
void blit_overlay(DkImage &dst, const uint32_t *px, uint32_t stride, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    if (!w || !h || x + w > g_sw || y + h > g_sh) return;
    const uint32_t off = ring_put(nullptr, w * h * 4, 256);
    uint32_t *o = reinterpret_cast<uint32_t *>(g_slots[g_si].ring_cpu + off);
    for (uint32_t r = 0; r < h; r++)
        for (uint32_t c = 0; c < w; c++) {
            const uint32_t p = px[(size_t)r * stride + c];
            o[(size_t)r * w + c] = (p & 0xFF00FF00u) | ((p >> 16) & 0xFF) | ((p & 0xFF) << 16);
        }
    DkImageView v;
    dkImageViewDefaults(&v, &dst);
    const DkCopyBuf src{ring_gpu(off), 0, 0};
    const DkImageRect r{x, y, 0, w, h, 1};
    dkCmdBufCopyBufferToImage(g_cmd, &src, &v, &r, 0);
}

// a replaced movie (RGBA from the CPU, or NV12/P010 converted on the GPU by nv12_pass); not used on the Switch 2
const uint8_t *g_vid_px = nullptr;
uint32_t g_vid_w = 0, g_vid_h = 0;
const uint8_t *g_vidn_px = nullptr;
uint32_t g_vidn_w = 0, g_vidn_h = 0, g_vidn_pitch = 0, g_vidn_uv = 0, g_vidn_flags = 0;
Img g_vid;
bool vid_img(uint32_t w, uint32_t h) {
    if (g_vid.ok && g_vid.w == w && g_vid.h == h) return true;
    img_free(g_vid);
    if (!img_make(g_vid, w, h, kColor, DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine)) return false;
    dkCmdBufBarrier(g_cmd, DkBarrier_None, DkInvalidateFlags_Descriptors);
    return true;
}
// An NV12/P010 picture (g_vidn_*) -> g_vid (RGBA): it goes to the ring and the nv12 shader reads it as a buffer.
bool nv12_pass() {
    if (!g_vidn_px || !g_vidn_w || !g_vidn_h || !g_blit_vs || !g_nv12_fs) return false;
    const uint64_t used = (uint64_t)g_vidn_uv + (uint64_t)g_vidn_pitch * ((g_vidn_h + 1) / 2);
    const uint32_t bytes = (uint32_t)((used + 3) & ~3ull);
    if (bytes + g_ring_off + 4096 >= kRing || !vid_img(g_vidn_w, g_vidn_h)) return false;
    const uint32_t off = ring_put(g_vidn_px, bytes, 256);
    barrier(DkBarrier_Fragments, DkInvalidateFlags_Image);
    DkCmdBuf c = g_cmd;
    DkImageView dv;
    dkImageViewDefaults(&dv, &g_vid.im);
    dkCmdBufBindRenderTarget(c, &dv, nullptr);
    const DkViewport vp{0, 0, (float)g_vidn_w, (float)g_vidn_h, 0, 1};
    dkCmdBufSetViewports(c, 0, &vp, 1);
    const DkViewportSwizzle sw{DkSwizzle_PositiveX, DkSwizzle_PositiveY, DkSwizzle_PositiveZ, DkSwizzle_PositiveW};
    dkCmdBufSetViewportSwizzles(c, 0, &sw, 1);
    const DkScissor sc{0, 0, g_vidn_w, g_vidn_h};
    dkCmdBufSetScissors(c, 0, &sc, 1);
    cull_none(c);
    const DkShader *sh[2] = {g_blit_vs, g_nv12_fs};
    dkCmdBufBindShaders(c, DkStageFlag_GraphicsMask, sh, 2);
    DkColorState cs;
    dkColorStateDefaults(&cs);
    dkColorStateSetBlendEnable(&cs, 0, false);
    dkCmdBufBindColorState(c, &cs);
    DkColorWriteState cw;
    dkColorWriteStateDefaults(&cw);
    dkColorWriteStateSetMask(&cw, 0, DkColorMask_RGBA);
    dkCmdBufBindColorWriteState(c, &cw);
    DkDepthStencilState ds;
    dkDepthStencilStateDefaults(&ds);
    ds.depthTestEnable = 0, ds.depthWriteEnable = 0, ds.stencilTestEnable = 0;
    dkCmdBufBindDepthStencilState(c, &ds);
    const int32_t ub[8] = {(int32_t)g_vidn_w, (int32_t)g_vidn_h, (int32_t)g_vidn_pitch, (int32_t)g_vidn_uv,
                           (int32_t)(g_vidn_flags & 1), (int32_t)((g_vidn_flags >> 1) & 1), (int32_t)((g_vidn_flags >> 2) & 1), 0};
    const uint32_t uo = ring_put(ub, sizeof ub, 256);
    dkCmdBufBindUniformBuffer(c, DkStage_Fragment, 0, ring_gpu(uo), 256);
    dkCmdBufBindStorageBuffer(c, DkStage_Fragment, 0, ring_gpu(off), bytes);
    dkCmdBufBindVtxAttribState(c, nullptr, 0);
    dkCmdBufBindVtxBufferState(c, nullptr, 0);
    dkCmdBufDraw(c, DkPrimitive_Triangles, 3, 1, 0, 0);
    barrier(DkBarrier_Fragments, DkInvalidateFlags_Image);
    g_b = Bound{};
    static uint32_t lw = 0, lh = 0;
    if (lw != g_vidn_w || lh != g_vidn_h) {
        vt::logf("dk: replaced movie %ux%u (pitch %u, %s, %u KB a picture)", g_vidn_w, g_vidn_h, g_vidn_pitch,
                 g_vidn_flags & 1 ? "P010" : "NV12", bytes >> 10);
        lw = g_vidn_w, lh = g_vidn_h;
    }
    return true;
}


std::vector<float> g_debug_vs;
uint32_t g_dw_frame = 0, g_dw_last = 0;



} // namespace

// ================================================================ interface (gxm_api.inc)

bool vertex_format_ok(uint32_t fmt, uint32_t comps) { return fmt <= 9 && comps >= 1 && comps <= 4; }

bool init(bool validation, bool window) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    (void)validation;
    DkDeviceMaker dm;
    dkDeviceMakerDefaults(&dm);
    dm.cbDebug = dbg_cb;
    nxp::boot_mark("opening the GPU");
    g_dev = dkDeviceCreate(&dm);
    if (!g_dev) return fail("dkDeviceCreate failed");
    nxp::boot_mark("GPU open");
    if (FILE *f = std::fopen((vt::data_path() + "/vitart_options.ini").c_str(), "r")) {
        char l[256];
        unsigned v;
        while (std::fgets(l, sizeof l, f)) {
            if (std::sscanf(l, "dk_tile=%u", &v) == 1) g_tile = v > 256 ? 256 : v;
            if (std::sscanf(l, "dk_depth=%u", &v) == 1) g_z24 = v != 32;
            if (std::sscanf(l, "dk_gpu_diag=%u", &v) == 1) g_diag = v != 0;
            if (std::sscanf(l, "dk_blit3d=%u", &v) == 1) g_blit3d = v != 0;
            if (std::sscanf(l, "dk_picdiag=%u", &v) == 1) g_picdiag = v != 0;
            if (std::sscanf(l, "dk_zcull=%u", &v) == 1) g_zcull = v != 0;
            if (std::sscanf(l, "dk_compress=%u", &v) == 1) g_comp = v ? DkImageFlags_HwCompression : 0;
            if (std::sscanf(l, "dk_height=%u", &v) == 1 && v >= 272 && v <= 2160) g_scale = v / 408.f, g_height_fixed = true; // internal picture height
            if (std::sscanf(l, "dk_aa=%u", &v) == 1) g_gfx[kGfxAA] = v != 0;
        }
        std::fclose(f);
    }
    kDepth = g_z24 ? DkImageFormat_Z24S8 : DkImageFormat_ZF32_X24S8;
    vt::logf("dk: cache em ladrilhos %s (dk_tile=%u), profundidade %s (dk_depth)", g_tile ? "on" : "off", g_tile,
             g_z24 ? "Z24S8" : "Z32F_S8");
    DkQueueMaker qm;
    dkQueueMakerDefaults(&qm, g_dev);
    qm.flags = DkQueueFlags_Graphics | DkQueueFlags_MediumPrio | (g_zcull ? 0 : DkQueueFlags_DisableZcull);
    qm.commandMemorySize = 1u << 20;
    qm.flushThreshold = 128u << 10;
    qm.perWarpScratchMemorySize = 0x10000; // the game's shaders use no local memory; room for any that would
    g_queue = dkQueueCreate(&qm);
    if (!g_queue) return fail("dkQueueCreate failed");

    g_img_heap.flags = DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image;
    const uint32_t dsz = kMaxImgDesc * sizeof(DkImageDescriptor) + kMaxSmpDesc * sizeof(DkSamplerDescriptor);
    g_desc_mem = mem_block(dsz, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
    { const uint64_t t0 = now_ns(); g_img_heap.reserve(nxp::memory_mb() < 5000 ? 4 : 12); vt::logf("dk: %zu MB of image memory ready in %.0f ms", g_img_heap.blocks.size() * 64, (now_ns() - t0) / 1e6); }
    if (!g_desc_mem) return fail("no memory for descriptors");
    g_img_desc = static_cast<DkImageDescriptor *>(dkMemBlockGetCpuAddr(g_desc_mem));
    g_smp_desc = reinterpret_cast<DkSamplerDescriptor *>(g_img_desc + kMaxImgDesc);
    g_img_desc_gpu = dkMemBlockGetGpuAddr(g_desc_mem);
    g_smp_desc_gpu = g_img_desc_gpu + kMaxImgDesc * sizeof(DkImageDescriptor);
    std::memset(g_img_desc, 0, dsz);
    for (uint32_t i = kMaxImgDesc; i-- > 0;) g_img_desc_free.push_back(i);
    sampler_idx(true, true, 2, 2, false, false, 31); // index 0: linear, clamped to the edge

    for (Slot &s : g_slots) {
        s.ring = mem_block(kRing + kRingSlack, DkMemBlockFlags_CpuCached | DkMemBlockFlags_GpuCached); // fast memcpy; written back at submit
        s.cmd = mem_block(kCmdMem, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuUncached);
        s.up = mem_block(kCmdChunk * 4, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuUncached);
        s.ts = mem_block(DK_MEMBLOCK_ALIGNMENT, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
        if (!s.ring || !s.cmd || !s.up || !s.ts) return fail("no memory for the picture slots");
        s.ring_cpu = static_cast<uint8_t *>(dkMemBlockGetCpuAddr(s.ring));
        s.ring_gpu = dkMemBlockGetGpuAddr(s.ring);
        std::memset(dkMemBlockGetCpuAddr(s.ts), 0, 64);
    }
    if (g_diag) {
        for (uint32_t i = 0; i < kSlots; i++) {
            g_dts[i] = mem_block(kDiagTs * 16, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
            g_drec[i].reserve(kDiagTs / 2);
        }
        vt::logf("dk: GPU time per draw is on (dk_gpu_diag=1): one slot in %u, a ranking every %u", kDiagEvery,
                 kDiagFrames);
    }
    DkCmdBufMaker cm;
    dkCmdBufMakerDefaults(&cm, g_dev);
    cm.cbAddMem = add_mem;
    cm.userData = nullptr;
    g_cmd = dkCmdBufCreate(&cm);
    cm.userData = reinterpret_cast<void *>(1);
    g_up = dkCmdBufCreate(&cm);
    g_code = mem_block(kCode, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code);
    if (!g_cmd || !g_up || !g_code) return fail("no memory for commands and code");
    if (!pak_open()) return false;
    g_blit_vs = shader_from_dksh(k_blit_vs, sizeof k_blit_vs), g_blit_fs = shader_from_dksh(k_blit_fs, sizeof k_blit_fs);
    g_fxaa_fs = shader_from_dksh(k_fxaa_fs, sizeof k_fxaa_fs), g_easu_fs = shader_from_dksh(k_easu_fs, sizeof k_easu_fs);
    g_scale_fs = shader_from_dksh(k_scale_fs, sizeof k_scale_fs);
    if (!g_blit_vs || !g_blit_fs || !g_fxaa_fs) return fail("built-in shaders do not load");
    g_post_fs = shader_from_dksh(k_post_fs, sizeof k_post_fs);
    vt::logf("dk: final pass %s", g_post_fs && g_fxaa_fs ? "ready" : "not available (shaders)");
    vt::logf("dk: target copies through the %s", g_blit3d && g_blit_vs && g_blit_fs ? "3D (dk_blit3d=1)" : "2D engine");

    {   // every program goes to the GPU's memory now: nothing left to load while playing
        const uint64_t t0 = now_ns();
        for (uint32_t i = 0; i < g_pak_n; i++) {
            shader_load(g_pak_idx[i].key);
        }
        vt::logf("dk: %u programs ready in %.0f ms (%u KB of code)", g_pak_n, (now_ns() - t0) / 1e6, g_code_off >> 10);
    }
    if (!reserve(64)) return false;
    const uint8_t white[4] = {255, 255, 255, 255};
    if (!upload_texture(g_white, 1, 1, white, false)) return false;
    if (window) {
        win::create(L"God of War");
        if (!create_swapchain()) return false;
    }
    vt::logf("dk: ready (ring %u MB x %u, image memory in blocks of %u MB)", kRing >> 20, kSlots,
             g_img_heap.chunk >> 20);
    return true;
}

bool draw(const Draw &d) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (!d.vs || !d.fs || !d.index_count || !d.vertex_count || !d.target_w || !d.target_h) return true;
    if (d.debug_vs) return true; // no read back in this renderer
    const DkShader *vs, *fs;
    {
        Timer t(g_stats.pipe_ns);
        vs = shader_for(d.vs, d.vs_size), fs = shader_for(d.fs, d.fs_size);
    }
    DKT("draw target %08x %ux%u prof %08x vc %u ic %u top %u raw %d attrs %u tex %u vu %u fu %u", d.target_addr, d.target_w,
        d.target_h, d.depth_addr, d.vertex_count, d.index_count, d.topology, (int)!d.raw_attrs.empty(),
        (unsigned)(d.raw_attrs.empty() ? d.attr_count : d.raw_attrs.size()), (unsigned)d.textures.size(), d.vert_uniforms_size,
        d.frag_uniforms_size);
    DKT("  estado blend %d %08x prof %u/%u sten %d tex:%s%s%s%s", (int)d.has_blend, d.blend, d.depth_func, (unsigned)d.depth_write,
        (int)d.stencil, d.textures.size() > 0 ? (d.textures[0].target_addr ? " target" : " img") : "",
        d.textures.size() > 1 ? (d.textures[1].target_addr ? " target" : " img") : "", d.textures.size() > 2 ? " +" : "",
        d.pbr ? " PBR" : "");
    if (!vs || !fs) return true; // a program that is not in the pack: the draw is left out (logged once)

    const bool raw = !d.raw_attrs.empty();
    const uint32_t na = raw ? (uint32_t)std::min<size_t>(d.raw_streams.size(), 16) : std::min<uint32_t>(d.attr_count, 16);
    uint64_t need = 64 * 1024 + (uint64_t)d.index_count * (d.index_data ? d.index_size : 4) + d.vert_uniforms_size +
                    d.frag_uniforms_size + 1024;
    if (raw)
        for (const VertexStream &st : d.raw_streams) need += st.size + 16;
    else
        need += (uint64_t)na * d.vertex_count * 16;
    uint64_t keys[16] = {};
    for (size_t i = 0; i < d.textures.size() && i < 16; i++) {
        const Texture &t = d.textures[i];
        if (t.target_addr || !t.rgba) continue;
        keys[i] = t.key ? t.key : fnv(t.rgba, (size_t)t.width * t.height * 4, fnv(&t.width, 8));
        if (!g_textures.count(keys[i])) need += (uint64_t)t.width * t.height * 4 * 2 + 4096;
    }
    if (need > kRing) return true;
    if (!reserve((uint32_t)need)) return false;
    Target *tgt;
    if (!get_target(d.target_addr, d.target_w, d.target_h, tgt)) return false;
    if (d.depth_addr) g_depth_owner[d.depth_addr] = d.target_addr;
    if (d.depth_write) g_dw_frame++;

    // textures: bindings 0..15 of the fragment program; empty = white
    const uint32_t white_smp = 0;
    DkResHandle tex[16];
    for (auto &h : tex) h = dkMakeTextureHandle(g_white.desc, white_smp);
    for (size_t ti = 0; ti < d.textures.size(); ti++) {
        const Texture &t = d.textures[ti];
        if (t.binding >= 16) continue;
        const bool mipped = t.mip_count != 0 && t.rgba && !t.target_addr;
        const uint32_t smp = t.depth ? sampler_idx(false, false, 2, 2, false, false, 31)
                                     : sampler_idx(t.mag & 1, t.min & 1, t.addr_u, t.addr_v, mipped, t.mip_filter & 1, t.lod_bias);
        if (t.target_addr) {
            uint32_t owner = t.target_addr;
            if (t.depth) {
                auto o = g_depth_owner.find(t.target_addr);
                if (o == g_depth_owner.end()) continue;
                owner = o->second;
            }
            auto it = g_targets.find(owner);
            if (it == g_targets.end()) continue;
            Target &src = it->second;
            if (t.depth) {
                tex[t.binding] = dkMakeTextureHandle(src.depth.desc, smp);
            } else if (&src == tgt) {
                // reads the target it draws to: the copy made when the scene began (as the Vita does, by tiles)
                src.le_a_si = true;
                if (!snap_own(src)) return false;
                bind_target(*tgt);
                tex[t.binding] = dkMakeTextureHandle(src.snap.desc, smp);
            } else {
                tex[t.binding] = dkMakeTextureHandle(src.color.desc, smp);
            }
            continue;
        }
        if (!t.rgba) continue;
        const uint64_t h = keys[ti];
        auto it = g_textures.find(h);
        if (it == g_textures.end()) {
            Tex nt;
            nt.born = g_frame_no, nt.video = t.slot != 0;
            if (!upload_texture(nt.img, t.width, t.height, t.rgba, mipped && t.width > 1 && t.height > 1)) return false;
            it = g_textures.emplace(h, nt).first;
        }
        it->second.used = g_frame_no;
        tex[t.binding] = dkMakeTextureHandle(it->second.img.desc, smp);
    }
    tgt->color.ok = true;

    // dados no anel
    Timer tr(g_stats.ring_ns);
    DkBufExtents vb[16];
    DkVtxBufferState vbs[16];
    DkVtxAttribState va[32];
    uint32_t nloc = 0;
    std::memset(va, 0, sizeof va);
    if (raw) {
        for (uint32_t k = 0; k < na; k++) {
            const VertexStream &st = d.raw_streams[k];
            const uint32_t off = ring_put_g(st.data, st.size, 16, false);
            vb[k] = {ring_gpu(off), st.size ? st.size : 16};
            vbs[k] = {st.stride, 0};
        }
        static const DkVtxAttribType types[10] = {DkVtxAttribType_Uscaled, DkVtxAttribType_Sscaled, DkVtxAttribType_Uscaled,
                                                  DkVtxAttribType_Sscaled, DkVtxAttribType_Unorm,   DkVtxAttribType_Snorm,
                                                  DkVtxAttribType_Unorm,   DkVtxAttribType_Snorm,   DkVtxAttribType_Float,
                                                  DkVtxAttribType_Float};
        static const DkVtxAttribSize s8[4] = {DkVtxAttribSize_1x8, DkVtxAttribSize_2x8, DkVtxAttribSize_3x8, DkVtxAttribSize_4x8};
        static const DkVtxAttribSize s16[4] = {DkVtxAttribSize_1x16, DkVtxAttribSize_2x16, DkVtxAttribSize_3x16, DkVtxAttribSize_4x16};
        static const DkVtxAttribSize s32[4] = {DkVtxAttribSize_1x32, DkVtxAttribSize_2x32, DkVtxAttribSize_3x32, DkVtxAttribSize_4x32};
        for (const VertexAttr &a : d.raw_attrs) {
            if (a.location >= 32 || a.stream >= na || a.fmt > 9 || a.comps < 1 || a.comps > 4) continue;
            DkVtxAttribState &s = va[a.location];
            s.bufferId = a.stream;
            s.isFixed = 0;
            s.offset = a.offset;
            const uint32_t c = a.comps - 1;
            s.size = a.fmt <= 1 || a.fmt == 4 || a.fmt == 5 ? s8[c] : a.fmt == 9 ? s32[c] : s16[c];
            s.type = types[a.fmt];
            nloc = std::max(nloc, a.location + 1);
        }
        // locations without an attribute: a fixed value
        for (uint32_t l = 0; l < nloc; l++)
            if (!va[l].type) va[l].isFixed = 1, va[l].size = DkVtxAttribSize_4x32, va[l].type = DkVtxAttribType_Float;
    } else {
        const uint32_t off = ring_put(d.attrs, na * d.vertex_count * 16, 16);
        for (uint32_t k = 0; k < na; k++) {
            vb[k] = {ring_gpu(off + k * d.vertex_count * 16), d.vertex_count * 16};
            vbs[k] = {16, 0};
            va[k].bufferId = k, va[k].offset = 0, va[k].size = DkVtxAttribSize_4x32, va[k].type = DkVtxAttribType_Float;
        }
        nloc = na;
    }
    const uint32_t isz = d.index_data ? d.index_size : 4;
    const uint32_t ioff = d.index_data ? ring_put_g(d.index_data, d.index_count * isz, 16, false)
                                       : ring_put(d.indices, d.index_count * isz, 16);
    const uint32_t vuoff = ring_put_g(d.vert_uniforms, d.vert_uniforms_size, DK_UNIFORM_BUF_ALIGNMENT, false);
    const uint32_t fuoff = ring_put_g(d.frag_uniforms, d.frag_uniforms_size, DK_UNIFORM_BUF_ALIGNMENT, false);

    // estado
    DkCmdBuf c = g_cmd;
    bind_target(*tgt);
    if (!g_b.valid || g_b.vs != vs || g_b.fs != fs) {
        const DkShader *sh[2] = {vs, fs};
        dkCmdBufBindShaders(c, DkStageFlag_GraphicsMask, sh, 2);
        g_b.vs = vs, g_b.fs = fs;
    }
    if (g_cull && (!g_b.valid || g_b.cull != d.cull)) {
        DkRasterizerState rs;
        dkRasterizerStateDefaults(&rs);
        rs.cullMode = d.cull == 0 ? DkFace_None : DkFace_Back;
        rs.frontFace = (d.cull == 1) == (g_cull == 1) ? DkFrontFace_CCW : DkFrontFace_CW; // the game names the side that is dropped
        dkCmdBufBindRasterizerState(c, &rs);
        g_b.cull = d.cull;
    }
    // blend
    uint32_t wmask = DkColorMask_RGBA;
    bool blend_on = false;
    DkBlendState bs;
    dkBlendStateDefaults(&bs);
    if (d.has_blend) {
        static const DkBlendFactor fac[12] = {DkBlendFactor_Zero,        DkBlendFactor_One,      DkBlendFactor_SrcColor,
                                              DkBlendFactor_InvSrcColor, DkBlendFactor_SrcAlpha, DkBlendFactor_InvSrcAlpha,
                                              DkBlendFactor_DstColor,    DkBlendFactor_InvDstColor, DkBlendFactor_DstAlpha,
                                              DkBlendFactor_InvDstAlpha, DkBlendFactor_SrcAlphaSaturate, DkBlendFactor_One};
        auto f = [](uint32_t v) { return v < 12 ? fac[v] : DkBlendFactor_One; };
        auto op = [](uint32_t v) {
            return v == 2 ? DkBlendOp_Sub : v == 3 ? DkBlendOp_RevSub : v == 4 ? DkBlendOp_Min : v == 5 ? DkBlendOp_Max : DkBlendOp_Add;
        };
        const uint32_t b = d.blend, m = b & 0xFF, cf = (b >> 8) & 15, af = (b >> 12) & 15;
        wmask = ((m & 2) ? DkColorMask_R : 0) | ((m & 4) ? DkColorMask_G : 0) | ((m & 8) ? DkColorMask_B : 0) | ((m & 1) ? DkColorMask_A : 0);
        blend_on = cf || af;
        bs.colorBlendOp = op(cf), bs.alphaBlendOp = op(af);
        bs.srcColorBlendFactor = cf ? f((b >> 16) & 15) : DkBlendFactor_One;
        bs.dstColorBlendFactor = cf ? f((b >> 20) & 15) : DkBlendFactor_Zero;
        bs.srcAlphaBlendFactor = af ? f((b >> 24) & 15) : DkBlendFactor_One;
        bs.dstAlphaBlendFactor = af ? f((b >> 28) & 15) : DkBlendFactor_Zero;
    }
    if (!g_b.valid || g_b.cs != (uint32_t)blend_on) {
        DkColorState cs;
        dkColorStateDefaults(&cs);
        dkColorStateSetBlendEnable(&cs, 0, blend_on);
        dkCmdBufBindColorState(c, &cs);
        g_b.cs = blend_on;
    }
    if (!g_b.valid || g_b.cw != wmask) {
        DkColorWriteState cw;
        dkColorWriteStateDefaults(&cw);
        dkColorWriteStateSetMask(&cw, 0, wmask);
        dkCmdBufBindColorWriteState(c, &cw);
        g_b.cw = wmask;
    }
    if (blend_on && (!g_b.valid || std::memcmp(&g_b.bs, &bs, sizeof bs))) {
        dkCmdBufBindBlendStates(c, 0, &bs, 1);
        g_b.bs = bs;
    }
    // depth and stencil (GXM's enums in Vulkan's order; deko3d's start at 1)
    DkDepthStencilState ds;
    dkDepthStencilStateDefaults(&ds);
    ds.depthTestEnable = 1;
    ds.depthWriteEnable = d.depth_write;
    ds.depthCompareOp = (DkCompareOp)((d.depth_func & 7) + 1);
    auto idle = [](const Stencil &s) { return (s.func & 7) == 7 && !s.fail && !s.zfail && !s.zpass; };
    const bool sten = d.stencil && !(idle(d.front) && idle(d.back));
    if (sten) {
        ds.stencilTestEnable = 1;
        ds.stencilFrontFailOp = (DkStencilOp)((d.front.fail & 7) + 1);
        ds.stencilFrontDepthFailOp = (DkStencilOp)((d.front.zfail & 7) + 1);
        ds.stencilFrontPassOp = (DkStencilOp)((d.front.zpass & 7) + 1);
        ds.stencilFrontCompareOp = (DkCompareOp)((d.front.func & 7) + 1);
        ds.stencilBackFailOp = (DkStencilOp)((d.back.fail & 7) + 1);
        ds.stencilBackDepthFailOp = (DkStencilOp)((d.back.zfail & 7) + 1);
        ds.stencilBackPassOp = (DkStencilOp)((d.back.zpass & 7) + 1);
        ds.stencilBackCompareOp = (DkCompareOp)((d.back.func & 7) + 1);
    } else {
        ds.stencilFrontPassOp = ds.stencilBackPassOp = DkStencilOp_Keep;
    }
    if (!g_b.valid || std::memcmp(&g_b.ds, &ds, sizeof ds)) {
        dkCmdBufBindDepthStencilState(c, &ds);
        g_b.ds = ds;
    }
    const uint8_t st6[6] = {d.front.wmask, d.front.ref, d.front.cmask, d.back.wmask, d.back.ref, d.back.cmask};
    if (sten && (!g_b.valid || std::memcmp(g_b.sten, st6, 6))) {
        dkCmdBufSetStencil(c, DkFace_Front, st6[0], st6[1], st6[2]);
        dkCmdBufSetStencil(c, DkFace_Back, st6[3], st6[4], st6[5]);
        std::memcpy(g_b.sten, st6, 6);
    }
    // GXM's viewport (screen = offset + scale * ndc), with D3D9's half pixel and the target's scale
    const float rsx = tgt->gw ? (float)tgt->color.w / (float)tgt->gw : g_scale;
    const float rsy = tgt->gh ? (float)tgt->color.h / (float)tgt->gh : g_scale;
    DkViewport vp{d.vps[0] - d.vps[1], d.vps[2] - d.vps[3], 2 * d.vps[1], 2 * d.vps[3], d.vps[4], d.vps[4] + d.vps[5]};
    vp.x = (vp.x + 0.5f) * rsx, vp.y = (vp.y + 0.5f) * rsy, vp.width *= rsx, vp.height *= rsy;
    vp.near = std::min(1.f, std::max(0.f, vp.near));
    vp.far = std::min(1.f, std::max(0.f, vp.far));
    // The viewport's size is also recorded as an unsigned clip rectangle: a negative height (GXM's vertical flip) becomes an
    // empty one and nothing is drawn. The flip goes to the swizzle instead.
    // Y is the opposite of Vulkan's here, so it is negated when the height was positive and left alone when it was
    // negative.
    int flip = 1;
    if (vp.height < 0) vp.y += vp.height, vp.height = -vp.height, flip = 0;
    if (vp.width < 0) vp.x += vp.width, vp.width = -vp.width, flip |= 2;
    if (!g_b.valid || g_b.flip != flip) {
        const DkViewportSwizzle sw{(flip & 2) ? DkSwizzle_NegativeX : DkSwizzle_PositiveX,
                                   (flip & 1) ? DkSwizzle_NegativeY : DkSwizzle_PositiveY, DkSwizzle_PositiveZ, DkSwizzle_PositiveW};
        dkCmdBufSetViewportSwizzles(c, 0, &sw, 1);
        g_b.flip = flip;
    }
    DKT("  vp %.1f %.1f %.1f %.1f z %.2f %.2f flip %d (vps %.1f %.1f %.1f %.1f)", vp.x, vp.y, vp.width, vp.height, vp.near, vp.far,
        flip, d.vps[0], d.vps[1], d.vps[2], d.vps[3]);
    if (!g_b.valid || std::memcmp(&g_b.vp, &vp, sizeof vp)) {
        dkCmdBufSetViewports(c, 0, &vp, 1);
        g_b.vp = vp;
    }
    if (!g_b.tex_ok || std::memcmp(g_b.tex, tex, sizeof tex)) {
        dkCmdBufBindTextures(c, DkStage_Fragment, 0, tex, 16);
        std::memcpy(g_b.tex, tex, sizeof tex);
        g_b.tex_ok = true;
    }
    g_b.valid = true;
    // memory (binding 1, read only by vertex programs) at the same offset as the uniforms, like Vulkan's dynamic
    // sets. No program reads binding 0 as storage and no fragment program uses 1, so those binds are left
    // out (each made the driver write its constant buffer again).
    const DkBufExtents vmem{ring_gpu(vuoff), kUBWindow};
    dkCmdBufBindStorageBuffers(c, DkStage_Vertex, 1, &vmem, 1);
    // uniforms are read as a UBO (constant cache, a window of up to 64 KB)
    const DkBufExtents vub{ring_gpu(vuoff), 0x10000}, fub{ring_gpu(fuoff), 0x10000};
    dkCmdBufBindUniformBuffers(c, DkStage_Vertex, 0, &vub, 1);
    dkCmdBufBindUniformBuffers(c, DkStage_Fragment, 0, &fub, 1);
    // vertex state equal to the previous draw's is not recorded again (each is tens of registers)
    if (g_b.nloc != nloc || std::memcmp(g_b.va, va, nloc * sizeof va[0])) {
        dkCmdBufBindVtxAttribState(c, va, nloc);
        std::memcpy(g_b.va, va, nloc * sizeof va[0]);
        g_b.nloc = nloc;
    }
    if (g_b.na != na || std::memcmp(g_b.vbs, vbs, na * sizeof vbs[0])) {
        dkCmdBufBindVtxBufferState(c, vbs, na);
        std::memcpy(g_b.vbs, vbs, na * sizeof vbs[0]);
        g_b.na = na;
    }
    dkCmdBufBindVtxBuffers(c, 0, vb, na);
    dkCmdBufBindIdxBuffer(c, isz == 2 ? DkIdxFormat_Uint16 : DkIdxFormat_Uint32, ring_gpu(ioff));
    const DkPrimitive prim = d.topology == 1 ? DkPrimitive_TriangleStrip : d.topology == 2 ? DkPrimitive_TriangleFan : DkPrimitive_Triangles;
    DKT("  DrawIndexed nloc %u na %u isz %u voff %u ring %u KB", nloc, na, isz, d.vertex_offset, g_ring_off >> 10);
    const bool dg = g_dcap[g_si] && (g_drec[g_si].size() + 1) * 2 <= kDiagTs;
    if (dg) dkCmdBufReportCounter(c, DkCounter_Timestamp, dkMemBlockGetGpuAddr(g_dts[g_si]) + 32 * g_drec[g_si].size());
    dkCmdBufDrawIndexed(c, prim, d.index_count, 1, 0, d.index_data ? d.vertex_offset : 0, 0);
    if (dg) {
        dkCmdBufReportCounter(c, DkCounter_Timestamp, dkMemBlockGetGpuAddr(g_dts[g_si]) + 32 * g_drec[g_si].size() + 16);
        auto hs = [](const DkShader *sh, const uint32_t *code, uint32_t sz) {
            auto it = g_sh_hash.find(sh);
            return it != g_sh_hash.end() ? it->second : (g_sh_hash[sh] = fnv(code, sz));
        };
        const uint32_t ntex = (uint32_t)std::min<size_t>(d.textures.size(), 255);
        g_drec[g_si].push_back({hs(vs, d.vs, d.vs_size), hs(fs, d.fs, d.fs_size), d.target_w << 16 | d.target_h, d.index_count,
                                (d.has_blend ? 1u : 0u) | (d.depth_write ? 2u : 0u) | (d.pbr ? 4u : 0u) | ntex << 8});
    }
    g_stats.draws++;
    return true;
}

void begin_scene(uint32_t color_addr, uint8_t stencil) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    DKT("begin_scene %08x", color_addr);
    auto it = g_targets.find(color_addr);
    if (!g_dev || it == g_targets.end() || !reserve(1024)) return;
    Target &t = it->second;
    bind_target(t);
    dkCmdBufClearDepthStencil(g_cmd, true, 1.0f, 0xFF, stencil);
    t.cena++;
    if (t.le_a_si) {
        snap_own(t);
        bind_target(t);
    }
}

bool read_target(uint32_t addr, std::vector<uint8_t> &rgba, uint32_t &w, uint32_t &h);

// Diagnostics of a black picture: mean colour and share of lit pixels of an RGBA read back.
void px_stats(const char *what, uint32_t addr, const uint8_t *p, uint32_t w, uint32_t h, uint32_t pitch_px) {
    uint64_t s[4] = {}, lit = 0;
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            const uint8_t *q = p + ((size_t)y * pitch_px + x) * 4;
            for (int c = 0; c < 4; c++) s[c] += q[c];
            lit += (q[0] | q[1] | q[2]) > 8;
        }
    const double n = (double)w * h;
    const uint8_t *m = p + ((size_t)(h / 2) * pitch_px + w / 2) * 4;
    vt::logf("dk diag q%llu %s %08x %ux%u: mean %.1f %.1f %.1f a %.1f, lit %.1f%%, centre %u %u %u %u",
             (unsigned long long)g_frame_no, what, addr, w, h, s[0] / n, s[1] / n, s[2] / n, s[3] / n, 100.0 * lit / n, m[0], m[1],
             m[2], m[3]);
}

void diag_target(uint32_t addr) {
    std::vector<uint8_t> px;
    uint32_t w, h;
    vt::logf("dk diag q%llu: %u targets, %u textures, scale %.3f", (unsigned long long)g_frame_no, (unsigned)g_targets.size(),
             (unsigned)g_textures.size(), g_scale);
    for (auto &kv : g_targets)
        vt::logf("dk diag   target %08x game %ux%u drawn %ux%u scenes %llu", kv.first, kv.second.gw, kv.second.gh, kv.second.color.w,
                 kv.second.color.h, (unsigned long long)kv.second.cena);
    if (!read_target(addr, px, w, h)) {
        vt::logf("dk diag q%llu: %08x is not a target", (unsigned long long)g_frame_no, addr);
        return;
    }
    px_stats("target", addr, px.data(), w, h, w);
    if (g_frame_no == 900) {
        const std::string p = nxp::root() + "/logs/dk_picture.ppm";
        if (std::FILE *f = std::fopen(p.c_str(), "wb")) {
            std::fprintf(f, "P6\n%u %u\n255\n", w, h);
            for (size_t i = 0; i < (size_t)w * h; i++) std::fwrite(&px[4 * i], 1, 3, f);
            std::fclose(f);
            vt::logf("dk diag: picture saved in %s", p.c_str());
        }
    }
}

// Reads images of the final pass before submitting (presenting goes on afterwards with a fresh command buffer).
void fsr_diag(const DkImageView &screen) {
    vt::logf("dk diag fsr: %s", g_fsr_info);
    struct R { const char *nome; const DkImageView *v; DkImageView own; uint32_t w, h; };
    R r[3] = {{"fsr fonte", nullptr, {}, 0, 0}, {"fsr easu", nullptr, {}, 0, 0}, {"fsr tela", &screen, {}, g_sw, g_sh}};
    if (g_fsr_src && g_fsr_src->ok) dkImageViewDefaults(&r[0].own, &g_fsr_src->im), r[0].v = &r[0].own, r[0].w = g_fsr_src->w, r[0].h = g_fsr_src->h;
    if (g_easu.ok) dkImageViewDefaults(&r[1].own, &g_easu.im), r[1].v = &r[1].own, r[1].w = g_easu.w, r[1].h = g_easu.h;
    DkMemBlock mb[3] = {};
    barrier(DkBarrier_Full, 0);
    for (int i = 0; i < 3; i++) {
        if (!r[i].v) continue;
        mb[i] = mem_block(r[i].w * r[i].h * 4, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
        if (!mb[i]) continue;
        const DkImageRect rc{0, 0, 0, r[i].w, r[i].h, 1};
        const DkCopyBuf cb{dkMemBlockGetGpuAddr(mb[i]), 0, 0};
        dkCmdBufCopyImageToBuffer(g_cmd, r[i].v, &rc, &cb, 0);
    }
    barrier(DkBarrier_Full, 0);
    submit();
    dkQueueWaitIdle(g_queue);
    for (int i = 0; i < 3; i++) {
        if (!mb[i]) {
            vt::logf("dk diag fsr: %s has no image", r[i].nome);
            continue;
        }
        px_stats(r[i].nome, 0, static_cast<const uint8_t *>(dkMemBlockGetCpuAddr(mb[i])), r[i].w, r[i].h, r[i].w);
        dkMemBlockDestroy(mb[i]);
    }
    // again into g_easu with the shader in test mode: 1 = only the source's sample, 2 = only the coordinate
    if (!g_easu.ok || !g_fsr_cur || !g_fsr_cur->ok) return;
    for (int m = 1; m <= 2; m++) {
        float ub[12];
        std::memcpy(ub, g_fsr_ub, sizeof ub);
        ub[8] = (float)m;
        DkImageView uv;
        dkImageViewDefaults(&uv, &g_easu.im);
        post_pass(uv, 0, 0, g_easu.w, g_easu.h, g_easu_fs, *g_fsr_cur, g_fsr_smp, ub, 12);
        DkMemBlock b = mem_block(g_easu.w * g_easu.h * 4, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
        if (!b) return;
        barrier(DkBarrier_Full, 0);
        const DkImageRect rc{0, 0, 0, g_easu.w, g_easu.h, 1};
        const DkCopyBuf cb{dkMemBlockGetGpuAddr(b), 0, 0};
        dkCmdBufCopyImageToBuffer(g_cmd, &uv, &rc, &cb, 0);
        barrier(DkBarrier_Full, 0);
        submit();
        dkQueueWaitIdle(g_queue);
        px_stats(m == 1 ? "fsr easu cru" : "fsr easu coord", 0, static_cast<const uint8_t *>(dkMemBlockGetCpuAddr(b)), g_easu.w, g_easu.h, g_easu.w);
        dkMemBlockDestroy(b);
    }
}

// Every target continues at another size: its picture is scaled over, nothing waits for the GPU and the images of the old
// size stay for the next change.
bool resize_targets(float scale) {
    if (!g_scale_fs || !reserve(256 * 1024)) return false;
    const vt::spike::Timer spent(vt::spike::resize);
    barrier(DkBarrier_Fragments, DkInvalidateFlags_Image);
    const uint32_t lin = sampler_idx(true, true, 2, 2, false, false, 31);
    for (auto &kv : g_targets) {
        Target &t = kv.second;
        const uint32_t w = scaled(t.gw, scale), h = scaled(t.gh, scale);
        if (w == t.color.w && h == t.color.h) continue;
        Target::Set old{t.color, t.depth, t.snap}, now;
        const uint32_t ow = t.color.w;
        bool fresh = true;
        if (auto it = t.other.find(w); it != t.other.end()) now = it->second, t.other.erase(it), fresh = false;
        else if (!img_make(now.color, w, h, kColor, DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine | g_comp) ||
                 !img_make(now.depth, w, h, kDepth, DkImageFlags_UsageRender)) {
            img_free(now.color), img_free(now.depth);
            return false; // sizes may differ between targets: the drawing code goes by each target's own size
        }
        t.color = now.color, t.depth = now.depth, t.snap = now.snap;
        t.other[ow] = old;
        g_b = Bound{};
        dkCmdBufBarrier(g_cmd, DkBarrier_None, DkInvalidateFlags_Descriptors);
        bind_target(t);
        if (fresh) dkCmdBufClearColorFloat(g_cmd, 0, DkColorMask_RGBA, 0, 0, 0, 0);
        dkCmdBufClearDepthStencil(g_cmd, true, 1.0f, 0xFF, 0);
        DkImageView cv;
        dkImageViewDefaults(&cv, &t.color.im);
        const float ub[4] = {1.f / w, 1.f / h, 0, 0};
        post_pass(cv, 0, 0, w, h, g_scale_fs, old.color, lin, ub, 4);
        t.snap_cena = UINT64_MAX;
    }
    barrier(DkBarrier_Fragments, DkInvalidateFlags_Image);
    g_b = Bound{};
    g_scale = scale;
    return true;
}
// Auto resolution: the GPU time of each picture says which height fits the frame time (time grows with the pixels). Down
// after three slow pictures out of eight, straight to a height that fits; up one step at a time after two calm seconds.
void auto_resolution() {
    const double ms = g_fgb_last;
    g_fgb_last = 0;
    if (g_res > 1 || g_height_fixed || ms <= 0) return;
    if (g_auto_skip) { g_auto_skip--; return; }
    static double hist[120];
    static uint32_t n = 0, slow = 0, calm_need = 120, last_up = 0;
    if (g_auto_skip == 0 && g_auto_reset) n = 0, slow = 0, g_auto_reset = false;
    const double budget = g_interval >= 2 ? 28.5 : 13.8;
    hist[n++ % 120] = ms;
    slow = 0;
    double sum = 0;
    for (uint32_t i = 0; i < 8 && i < n; i++) {
        const double v = hist[(n - 1 - i) % 120];
        if (v > budget) slow++, sum += v;
    }
    auto go = [&](uint32_t to, double from_ms) {
        if (!resize_targets(kAutoH[to] / 408.f)) { g_auto_skip = 600; return; }
        static uint32_t lines = 0;
        if (lines++ < 200) vt::logf("Auto resolution: %.0f -> %.0f lines (GPU %.1f ms of %.1f)", kAutoH[g_auto], kAutoH[to], from_ms, budget);
        g_auto = to, g_auto_skip = 3, n = 0;
    };
    if (static const char *cyc = getenv("RESCYCLE"); cyc) { // test: another size every so many pictures
        if (g_frame_no % atoi(cyc) == 0) go((g_auto + 3) % kAutoN, ms);
        return;
    }
    if (slow >= 3 && g_auto + 1 < kAutoN) {
        const double t = sum / slow;
        uint32_t to = g_auto + 1;
        while (to + 1 < kAutoN && t * (kAutoH[to] * kAutoH[to]) / (kAutoH[g_auto] * kAutoH[g_auto]) > 0.93 * budget) to++;
        // a step up that did not last: the next one waits longer (up to 30 s)
        calm_need = g_frame_no - last_up < 600 ? std::min(calm_need * 2, 1800u) : 120;
        go(to, t);
    } else if (g_auto && n >= calm_need) {
        double worst[4] = {}; // the fourth slowest of the last 120: single hiccups do not count
        for (double v : hist)
            for (int k = 0; k < 4; k++) if (v > worst[k]) std::swap(v, worst[k]);
        const double r = kAutoH[g_auto - 1] / kAutoH[g_auto];
        if (worst[3] * r * r < 0.85 * budget) last_up = (uint32_t)g_frame_no, go(g_auto - 1, worst[3]);
    }
}

// The program is closing: no picture starts any more, and the lock is left to stop() below.
std::atomic<bool> g_stopping{false}, g_acquiring{false};
void park_if_stopping(std::unique_lock<std::recursive_mutex> &lock) {
    if (!g_stopping) return;
    lock.unlock();
    for (;;) svcSleepThread(1000000000ll);
}

bool present(uint32_t addr) {
    std::unique_lock<std::recursive_mutex> lock(g_lock); // free during the wait for the swapchain's image (below)
    park_if_stopping(lock);
    if (!g_dev) return false;
    bool diag = g_picdiag && g_frame_no && g_frame_no % 300 == 0; // reads the picture back (half a second): only with dk_picdiag=1
    if (diag) diag_target(addr);
    DkMemBlock diag_mb = nullptr;
    if (!g_swap && !create_swapchain()) return false;
    win::pump();
    if (win::take_resized() && !create_swapchain()) return false;
    if (const uint32_t iv = g_interval; iv != g_interval_set) dkSwapchainSetSwapInterval(g_swap, iv), g_interval_set = iv;
    g_dw_last = g_dw_frame, g_dw_frame = 0;
    {
        // the picture's draws go to the GPU before waiting for the swapchain's image (which follows the vsync)
        // a replaced movie's picture goes to the ring when presenting
        if (!reserve(g_vidn_px ? (24u << 20) : (8u << 20))) return false;
        dkCmdBufReportCounter(g_cmd, DkCounter_Timestamp, dkMemBlockGetGpuAddr(g_slots[g_si].ts) + 32);
        g_slots[g_si].mid = true;
        submit();
        {
            constexpr int pass = 1; // which pair of the slot's stamps
            DKT("present %08x: acquire", addr);
            // dkQueueAcquireImage = the wait for the window (vsync, up to a whole picture) + the fence's wait in the queue.
            // The window's touches neither the queue nor the command buffer: it runs without g_lock, and the recording of the
            // next picture goes on (it used to stop in begin_scene). Only this thread touches the swapchain.
            // Afterwards the ring may have been used (or the slot changed): room is reserved again.
            int slot = 0;
            DkFence acq{};
            const uint32_t wsi = g_si;
            const bool wts = g_open;
            if (wts) dkCmdBufReportCounter(g_cmd, DkCounter_Timestamp, dkMemBlockGetGpuAddr(g_slots[wsi].ts) + kWaitTs + 32 * pass), submit();
            park_if_stopping(lock);
            g_acquiring = true;
            lock.unlock();
            dkSwapchainAcquireImage(g_swap, &slot, &acq);
            g_acquiring = false;
            lock.lock();
            park_if_stopping(lock);
            dkQueueWaitFence(g_queue, &acq);
            if (wts && g_open && g_si == wsi) {
                dkCmdBufReportCounter(g_cmd, DkCounter_Timestamp, dkMemBlockGetGpuAddr(g_slots[wsi].ts) + kWaitTs + 32 * pass + 16);
                g_slots[wsi].waits |= 1u << pass;
            }
            if (!reserve(g_vidn_px ? (24u << 20) : (8u << 20))) return false;
            DKT("  image %d", slot);
            DkImage &dst = g_swap_img[slot];
            auto it = g_targets.find(addr);
            Img *src = it != g_targets.end() ? &it->second.color : nullptr;
            barrier(DkBarrier_Fragments, 0);
            g_b.target = nullptr;
            if (g_vidn_px) {
                if (nv12_pass()) src = &g_vid;
                g_vidn_px = nullptr;
            }
            if (g_vid_px) {
                if (vid_img(g_vid_w, g_vid_h) && (uint64_t)g_vid_w * g_vid_h * 4 + g_ring_off < kRing) {
                    const uint32_t off = ring_put(g_vid_px, g_vid_w * g_vid_h * 4, 256);
                    DkImageView v;
                    dkImageViewDefaults(&v, &g_vid.im);
                    const DkCopyBuf cb{ring_gpu(off), 0, 0};
                    const DkImageRect r{0, 0, 0, g_vid_w, g_vid_h, 1};
                    dkCmdBufCopyBufferToImage(g_cmd, &cb, &v, &r, 0);
                    barrier(DkBarrier_Full, 0);
                    src = &g_vid;
                }
                g_vid_px = nullptr;
            }
            // rectangle on the screen with the game's proportions (nearly 16:9 fills the screen)
            const double sw = g_sw, sh = g_sh, sa = src ? (double)src->w / src->h : sw / sh;
            uint32_t dw = g_sw, dh = (uint32_t)(sw / sa + 0.5);
            if (dh > g_sh) dh = g_sh, dw = (uint32_t)(sh * sa + 0.5);
            if (std::fabs(sa / (sw / sh) - 1.0) < 0.015) dw = g_sw, dh = g_sh;
            const uint32_t dx = (g_sw - dw) / 2, dy = (g_sh - dh) / 2;
            DkImageView dv;
            dkImageViewDefaults(&dv, &dst);
            if (dw != g_sw || dh != g_sh || !src) {
                dkCmdBufBindRenderTarget(g_cmd, &dv, nullptr);
                const DkScissor sc{0, 0, g_sw, g_sh};
                dkCmdBufSetScissors(g_cmd, 0, &sc, 1);
                dkCmdBufClearColorFloat(g_cmd, 0, DkColorMask_RGBA, 0, 0, 0, 1);
                barrier(DkBarrier_Fragments, 0);
            }
            if (src) {
                DkImageView sv;
                dkImageViewDefaults(&sv, &src->im);
                // the border the half pixel leaves undrawn at scales above 1 (see gxm_vk.cpp)
                uint32_t ex = 0, ey = 0;
                if (src != &g_vid && it != g_targets.end() && g_scale > 1.f) {
                    ex = ey = std::min<uint32_t>(4, (uint32_t)std::ceil(0.5f * g_scale - 0.5f - 1e-3f));
                }
                const DkImageRect sr{ex, ey, 0, src->w - 2 * ex, src->h - 2 * ey, 1};
                const DkImageRect dr{dx, dy, 0, dw, dh, 1};
                if (!(post_on() && post_present(*src, ex, ey, dv, dx, dy, dw, dh)))
                    dkCmdBufBlitImage(g_cmd, &sv, &sr, &dv, &dr, DkBlitFlag_FilterLinear | DkBlitFlag_ModeBlit, 0);
            }
            // overlays on top (copies after the picture)
            bool ovl_barrier = false;
            auto before_ovl = [&] {
                if (!ovl_barrier) barrier(DkBarrier_Full, 0), ovl_barrier = true;
            };
            {
                static std::vector<uint32_t> text;
                uint32_t w, h;
                if (ovl::fps_frame(g_sh, text, w, h)) {
                    before_ovl();
                    const uint32_t m = g_sh / 60;
                    blit_overlay(dst, text.data(), w, dx + m, dy + m, w, h);
                }
            }
            {
                const BannerImage *bi = nullptr;
                int32_t x0 = 0, y0 = 0;
                if (ovl::trophy_frame((int32_t)dx, (int32_t)dy, (int32_t)dw, (int32_t)dh, bi, x0, y0) && x0 >= 0 && y0 >= 0 &&
                    x0 < (int32_t)g_sw && y0 + bi->h <= g_sh) {
                    before_ovl();
                    for (uint32_t y = 0; y < bi->h; y++) {
                        const uint32_t from = y < bi->row_from.size() ? bi->row_from[y] : 0;
                        uint32_t to = y < bi->row_to.size() ? bi->row_to[y] : bi->w;
                        to = std::min<uint32_t>(to, g_sw - (uint32_t)x0);
                        if (to > from) blit_overlay(dst, bi->px.data() + (size_t)y * bi->w + from, bi->w, x0 + from, y0 + y, to - from, 1);
                    }
                }
            }
            if (g_fsr_diag > 0 && --g_fsr_diag == 0) fsr_diag(dv);
            if (diag && !diag_mb) {
                diag_mb = mem_block(g_sw * g_sh * 4, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
                if (diag_mb) {
                    barrier(DkBarrier_Full, 0);
                    const DkImageRect r{0, 0, 0, g_sw, g_sh, 1};
                    const DkCopyBuf cb{dkMemBlockGetGpuAddr(diag_mb), 0, 0};
                    dkCmdBufCopyImageToBuffer(g_cmd, &dv, &r, &cb, 0);
                }
            }
            slot_end();
            dkQueuePresentImage(g_queue, g_swap, slot);
            DKT("  shown");
            if (diag_mb) {
                dkQueueWaitIdle(g_queue);
                px_stats("screen", addr, static_cast<const uint8_t *>(dkMemBlockGetCpuAddr(diag_mb)), g_sw, g_sh, g_sw);
                dkMemBlockDestroy(diag_mb);
                diag_mb = nullptr;
                diag = false;
            }
            win::presented();
        }
    }
    g_frame_no++;
    evict_textures();
    auto_resolution();
    return true;
}

void end_frame() {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    DKT("end_frame");
    if (!g_dev) return;
    slot_end();
    dkQueueWaitIdle(g_queue);
}

bool read_target(uint32_t addr, std::vector<uint8_t> &rgba, uint32_t &w, uint32_t &h) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    DKT("read_target %08x", addr);
    auto it = g_targets.find(addr);
    if (!g_dev || it == g_targets.end() || !reserve(1024)) return false;
    Img &im = it->second.color;
    w = im.w, h = im.h;
    DkMemBlock mb = mem_block(w * h * 4, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
    if (!mb) return false;
    barrier(DkBarrier_Full, 0);
    DkImageView v;
    dkImageViewDefaults(&v, &im.im);
    const DkImageRect r{0, 0, 0, w, h, 1};
    const DkCopyBuf dst{dkMemBlockGetGpuAddr(mb), 0, 0};
    dkCmdBufCopyImageToBuffer(g_cmd, &v, &r, &dst, 0);
    slot_end();
    dkQueueWaitIdle(g_queue);
    rgba.resize((size_t)w * h * 4);
    std::memcpy(rgba.data(), dkMemBlockGetCpuAddr(mb), rgba.size());
    dkMemBlockDestroy(mb);
    return true;
}

void draw_enemy_bars(uint32_t color_addr, const EnemyBar *bars, uint32_t n) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    auto it = g_targets.find(color_addr);
    if (!g_dev || !n || it == g_targets.end()) return;
    Img &im = it->second.color;
    if (!reserve(n * (im.h * im.h / 64 * 4 + 64 * 1024))) return;
    std::vector<uint32_t> px;
    std::vector<Span> spans;
    bool first = true;
    DkImageView v;
    dkImageViewDefaults(&v, &im.im);
    for (uint32_t i = 0; i < n; i++) {
        uint32_t bw, bh;
        int32_t x0, y0;
        if (!ovl::enemy_bar(im.w, im.h, bars[i], px, bw, bh, x0, y0, spans)) continue;
        if (first) barrier(DkBarrier_Full, 0), first = false;
        for (const Span &s : spans) {
            const uint32_t off = ring_put(px.data() + (size_t)s.y * bw + s.x, s.w * 4, 256);
            const DkCopyBuf cb{ring_gpu(off), 0, 0};
            const DkImageRect r{(uint32_t)(x0 + (int32_t)s.x), (uint32_t)(y0 + (int32_t)s.y), 0, s.w, 1, 1};
            dkCmdBufCopyBufferToImage(g_cmd, &cb, &v, &r, 0);
        }
    }
    if (!first) barrier(DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_L2Cache);
}

void shutdown() {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (!g_dev) return;
    slot_end();
    dkQueueWaitIdle(g_queue);
}

// Closing, from the main thread: takes the renderer's lock for good (every call into the renderer needs it, so none can reach
// the GPU after this), lets the GPU finish and gives the window back. False when the drawing thread did not let go in time.
bool stop(int ms) {
    g_stopping = true;
    while (!g_lock.try_lock()) { if (ms-- <= 0) return false; svcSleepThread(1000000); }
    if (!g_dev) return true;
    // waiting for the window's next image, it holds no lock; behind the HOME Menu that wait may not end
    for (int i = 0; g_acquiring && i < 200; i++) svcSleepThread(1000000);
    dkQueueWaitIdle(g_queue);
    if (!g_acquiring) destroy_swapchain();
    return true;
}

bool window_closed() { return win::closed(); }
bool window_rect(int &x, int &y, int &w, int &h) { return win::rect(x, y, w, h); }
bool pointer(float &nx, float &ny) { return win::pointer(nx, ny); }
bool has_focus() { return win::focused(); }
void notify(const std::string &text) { win::notify(text); }
void set_borderless(bool on) { g_gfx[kGfxAA] = on; } // the menu line "Anti-aliasing" uses this option
bool is_borderless() { return g_gfx[kGfxAA] != 0; }

bool is_target(uint32_t addr) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    return g_targets.count(addr) != 0;
}
bool is_depth(uint32_t addr) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    return g_depth_owner.count(addr) != 0;
}
std::vector<uint32_t> targets() {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    std::vector<uint32_t> v;
    for (auto &kv : g_targets) v.push_back(kv.first);
    return v;
}

// Internal scale: the targets are made again (cleared) at the new scale at the next draw.
uint32_t render_scale() { return (uint32_t)(g_scale + 0.5f); }
uint32_t auto_render_scale() { return 1; }
bool set_render_scale_f(float s) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (s < 0.25f || s > 6.f) return false;
    if (std::fabs(s - g_scale) < 1e-4f) return true;
    if (g_dev && !(g_swap && resize_targets(s))) {
        slot_end();
        dkQueueWaitIdle(g_queue);
        destroy_targets();
    }
    g_scale = s;
    vt::logf("dk: internal scale %.3fx", s);
    return true;
}
// Options > Graphics > Resolution: 1 Auto (720 to 1440 lines by GPU time), 2 1080p, 3 1440p, 4 4K.
bool set_render_scale(uint32_t v) {
    if (g_height_fixed) return true;
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    v = v < 1 || v > 4 ? 1 : v;
    if (v == g_res) return true;
    g_res = v, g_auto = kAutoStart, g_auto_skip = 3, g_auto_reset = true;
    static const float h[5] = {0, kAutoH[kAutoStart], 1080, 1440, 2160};
    return set_render_scale_f(h[v] / 408.f);
}
void set_upscaler(uint32_t mode, uint32_t sharp) {
    set_gfx(kGfxUpscale, mode);
    set_gfx(kGfxSharp, sharp);
}
void set_gfx(uint32_t id, uint32_t v) {
    if (id >= kGfxCount) return;
    static const uint32_t kMax[kGfxCount] = {1, 1, 10, 16, 8, 8, 2, 1};
    v = std::min(v, kMax[id]);
    if (id == kGfxAniso) {
        v = v >= 16 ? 16 : v >= 8 ? 8 : v >= 4 ? 4 : v >= 2 ? 2 : 1;
        std::lock_guard<std::recursive_mutex> lock(g_lock);
        g_aniso = v; // new samplers from here on; draws ask by key every picture
    }
    if (g_gfx[id].exchange(v) != v) {
        vt::logf("dk: graphics option %u = %u", id, v);
        if (id == kGfxUpscale && v) g_fsr_diag = 3;
    }
}
uint32_t gfx(uint32_t id) { return id < kGfxCount ? g_gfx[id].load() : 0; }
void set_dynamic_res(uint32_t, uint32_t) {}
float aspect_widen() { return 1.f; }
bool set_aspect_widen(float w) { return std::fabs(w - 1.f) < 0.002f; }
void set_fps_counter(bool on) { ovl::set_fps_counter(on); }
uint32_t measured_fps() { return ovl::measured_fps(); }
void set_frame_gen(uint32_t mode) {
    (void)mode;
}
void set_frame_gen_flow(uint32_t den) {
    (void)den;
}
uint32_t frame_gen_flow() {
    return 2;
}
void set_gpu_diag(bool on) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (on && !g_dts[0])
        for (uint32_t i = 0; i < kSlots; i++) {
            g_dts[i] = mem_block(kDiagTs * 16, DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached);
            g_drec[i].reserve(kDiagTs / 2);
        }
    if (on == g_diag) return;
    g_diag = on;
    for (uint32_t i = 0; i < kSlots; i++) g_dcap[i] = false, g_drec[i].clear();
    g_dacc.clear(), g_dtgt.clear();
    g_d_draw = g_d_gap = g_d_tris = g_d_slot_ns = 0, g_d_frames = g_d_draws = 0;
    g_d_wait = g_d_gpu = 0, g_d_all = 0, g_d_t0 = 0;
    vt::logf("dk: GPU diagnostics %s from the menu", on ? "on" : "off");
}
int gpu_diag() { return g_diag ? 1 : 0; }
bool frame_gen_available(uint32_t mode) {
    return mode == 0;
}
void set_vsync(bool on, bool) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (on != g_vsync) g_vsync = on, g_vsync_dirty = true;
}
uint32_t last_frame_depth_writes() { return g_dw_last; }
void set_post_bypass(bool) {}
void post_stats(uint32_t out[6]) { std::memset(out, 0, 6 * sizeof(uint32_t)); }
void post_focus_values(float out[4]) { std::memset(out, 0, 4 * sizeof(float)); }
void set_video_frame(const uint8_t *rgba, uint32_t w, uint32_t h) {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    g_vid_px = rgba, g_vid_w = w, g_vid_h = h;
}
void notify_trophy(const TrophyBanner &t) { ovl::trophy_push(t); }
const char *last_error() { return g_err.c_str(); }
const std::vector<float> &debug_vs_output() { return g_debug_vs; }
Stats take_stats() {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    Stats s = g_stats;
    g_stats = {};
    return s;
}
Stats peek_stats() {
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    return g_stats;
}

} // namespace gvk::dk
namespace gvk {
bool pbr_supported() { return false; }
void set_swap_interval(uint32_t n) { dk::g_interval = n < 1 ? 1 : n > 4 ? 4 : n; }
}
namespace nxp {
bool shader_info(uint64_t h, uint32_t &sampled) {
    using namespace gvk::dk;
    std::lock_guard<std::recursive_mutex> lock(g_lock);
    if (!pak_open()) return false;
    const PakEnt *e = pak_find(h);
    if (e) sampled = e->sampled;
    return e != nullptr;
}
}
#endif // __SWITCH__
