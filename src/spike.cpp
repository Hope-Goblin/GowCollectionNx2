#include "spike.h"
#include "vitart.h"
#include <chrono>
#include <cstdio>
#include <cstring>
namespace vt::spike {
static std::atomic<uint64_t> g_sum[kinds], g_max[kinds];
static std::atomic<uint32_t> g_n[kinds];
static const char *kName[kinds] = {"files", "texture decode", "saving", "queue full", "shader load", "image memory", "resolution"};
static uint64_t now() { return (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void add(Kind k, uint64_t ns) {
    g_sum[k].fetch_add(ns, std::memory_order_relaxed), g_n[k].fetch_add(1, std::memory_order_relaxed);
    uint64_t m = g_max[k].load(std::memory_order_relaxed);
    while (ns > m && !g_max[k].compare_exchange_weak(m, ns, std::memory_order_relaxed)) {}
}
Timer::Timer(Kind k) : k(k), t0(now()) {}
Timer::~Timer() { add(k, now() - t0); }

static const char *kThread[3] = {"main", "Render", "gpu record"};
static uint64_t g_cpu[3];
#if defined(__SWITCH__) && !defined(__linux__)
static std::atomic<uint32_t> g_h[3];
void thread(const char *name) {
    for (int i = 0; i < 3; i++) if (!std::strcmp(name, kThread[i])) g_h[i] = threadGetCurHandle();
}
static uint64_t cpu(int i) {
    u64 t = 0;
    return g_h[i] && R_SUCCEEDED(svcGetInfo(&t, InfoType_ThreadTickCount, g_h[i], TickCountInfo_Total)) ? armTicksToNs(t) : 0;
}
#else
void thread(const char *) {}
static uint64_t cpu(int) { return 0; }
#endif
std::string text() {
    std::string s;
    char b[96];
    for (int i = 0; i < 3; i++) {
        const uint64_t t = cpu(i);
        std::snprintf(b, sizeof b, "%s%s %.1f", i ? ", " : "work: ", kThread[i], t > g_cpu[i] ? (t - g_cpu[i]) / 1e6 : 0.0), s += b;
    }
    for (int k = 0; k < kinds; k++)
        if (const uint32_t n = g_n[k]) std::snprintf(b, sizeof b, "; %s %u x, %.1f ms (longest %.1f)", kName[k], n, g_sum[k] / 1e6, g_max[k] / 1e6), s += b;
    return s;
}
void next() {
    for (int k = 0; k < kinds; k++) g_sum[k] = 0, g_max[k] = 0, g_n[k] = 0;
    for (int i = 0; i < 3; i++) g_cpu[i] = cpu(i);
}
}
