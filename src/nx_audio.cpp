// Sound output of the Switch 2 build: the game's ports mixed to one stereo voice.
#include "nx.h"
#include "vitart.h"
#include "host_audio.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <thread>
#include <vector>
#include <malloc.h>
// ------------------------------------------------------------------ sound (audren, one stereo voice)
namespace hostaudio {
namespace {
struct Port { uint32_t freq = kRate; std::vector<float> ring; size_t head = 0, size = 0; bool playing = false; double frac = 0; float last[2] = {}; };
std::mutex g_m;
std::map<int, Port> g_ports;
int g_next = 1;
std::atomic<bool> g_started{false}, g_ok{false}, g_silent{false};
Stats g_stats;
constexpr size_t kCap = kRate / 2, kPre = 1536;
constexpr uint32_t kFrames = 480, kBufs = 4;
void push(Port &p, float l, float r) {
    if (p.size == kCap) p.head = (p.head + 1) % kCap, p.size--;
    const size_t at = (p.head + p.size) % kCap;
    p.ring[2 * at] = l, p.ring[2 * at + 1] = r, p.size++;
}
void mix(int16_t *out) {
    static float acc[kFrames * 2];
    std::memset(acc, 0, sizeof acc);
    {
        std::lock_guard<std::mutex> l(g_m);
        if (!g_silent)
            for (auto &[id, p] : g_ports) {
                if (!p.playing) { if (p.size < kPre) continue; p.playing = true; }
                const size_t n = std::min<size_t>(kFrames, p.size);
                for (size_t i = 0; i < n; i++) { const size_t at = (p.head + i) % kCap; acc[2 * i] += p.ring[2 * at], acc[2 * i + 1] += p.ring[2 * at + 1]; }
                p.head = (p.head + n) % kCap, p.size -= n;
                if (n < kFrames) g_stats.underruns++, p.playing = false;
            }
        g_stats.mixed += kFrames;
    }
    for (size_t i = 0; i < kFrames * 2; i++) {
        float x = acc[i]; const float a = std::fabs(x);
        if (a > .9f) x = std::copysign(.9f + .1f * std::tanh((a - .9f) / .1f), x);
        out[i] = (int16_t)std::clamp(x * 32767.f, -32768.f, 32767.f);
    }
}
#ifdef HOST_AUDIO_TEST // test program: the mix goes to a file, at the console's pace
void mixer() {
    std::FILE *f = std::fopen(getenv("MIXOUT") ? getenv("MIXOUT") : "/dev/null", "wb");
    g_ok = true, g_started = true;
    auto t = std::chrono::steady_clock::now();
    for (;;) { static int16_t b[kFrames * 2]; mix(b); std::fwrite(b, 1, sizeof b, f); t += std::chrono::milliseconds(10); std::this_thread::sleep_until(t); }
}
#else
void mixer() {
    static const AudioRendererConfig cfg = {.output_rate = AudioRendererOutputRate_48kHz, .num_voices = 4, .num_effects = 0,
                                            .num_sinks = 1, .num_mix_objs = 1, .num_mix_buffers = 2};
    static AudioDriver drv;
    static AudioDriverWaveBuf wb[kBufs];
    static const u8 ch[2] = {0, 1};
    Result rc = audrenInitialize(&cfg);
    if (R_SUCCEEDED(rc)) { rc = audrvCreate(&drv, &cfg, 2); if (R_FAILED(rc)) audrenExit(); }
    const size_t bytes = kFrames * 4, pool = (bytes * kBufs + AUDREN_MEMPOOL_ALIGNMENT - 1) & ~(size_t)(AUDREN_MEMPOOL_ALIGNMENT - 1);
    uint8_t *mem = R_SUCCEEDED(rc) ? static_cast<uint8_t *>(aligned_alloc(AUDREN_MEMPOOL_ALIGNMENT, pool)) : nullptr;
    if (!mem) { vt::logf("nx: no sound output (audren 0x%x)", rc); g_started = true; return; }
    std::memset(mem, 0, pool);
    armDCacheFlush(mem, pool);
    audrvMemPoolAttach(&drv, audrvMemPoolAdd(&drv, mem, pool));
    audrvDeviceSinkAdd(&drv, AUDREN_DEFAULT_DEVICE_NAME, 2, ch);
    audrvUpdate(&drv);
    audrenStartAudioRenderer();
    audrvVoiceInit(&drv, 0, 2, PcmFormat_Int16, kRate);
    audrvVoiceSetDestinationMix(&drv, 0, AUDREN_FINAL_MIX_ID);
    audrvVoiceSetMixFactor(&drv, 0, 1.f, 0, 0), audrvVoiceSetMixFactor(&drv, 0, 0.f, 0, 1);
    audrvVoiceSetMixFactor(&drv, 0, 0.f, 1, 0), audrvVoiceSetMixFactor(&drv, 0, 1.f, 1, 1);
    audrvVoiceStart(&drv, 0);
    for (uint32_t i = 0; i < kBufs; i++) {
        wb[i] = {};
        wb[i].data_raw = mem, wb[i].size = pool;
        wb[i].start_sample_offset = (s32)(i * kFrames), wb[i].end_sample_offset = (s32)((i + 1) * kFrames);
    }
    g_stats.latency_ms = kBufs * kFrames * 1000 / kRate;
    g_ok = true, g_started = true;
    vt::logf("nx: sound through audren");
    for (;;) {
        for (uint32_t i = 0; i < kBufs; i++) {
            if (wb[i].state != AudioDriverWaveBufState_Free && wb[i].state != AudioDriverWaveBufState_Done) continue;
            int16_t *p = reinterpret_cast<int16_t *>(mem + i * bytes);
            mix(p);
            armDCacheFlush(p, bytes);
            audrvVoiceAddWaveBuf(&drv, 0, &wb[i]);
            if (!audrvVoiceIsPlaying(&drv, 0)) audrvVoiceStart(&drv, 0);
        }
        audrvUpdate(&drv);
        audrenWaitFrame();
    }
}
#endif
}
bool start() {
    static std::once_flag f;
    std::call_once(f, [] { vt::spawn_detached(mixer, "audio"); });
    while (!g_started) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return g_ok;
}
int open_port(uint32_t freq) { std::lock_guard<std::mutex> l(g_m); const int id = g_next++; Port &p = g_ports[id]; p.freq = freq ? freq : kRate; p.ring.assign(kCap * 2, 0.f); return id; }
void close_port(int id) { std::lock_guard<std::mutex> l(g_m); g_ports.erase(id); }
void write(int id, const int16_t *src, uint32_t n, bool st, int vl, int vr) {
    std::lock_guard<std::mutex> l(g_m);
    auto it = g_ports.find(id);
    if (it == g_ports.end() || !n) return;
    Port &p = it->second;
    const float gl = vl / (32768.f * 32768.f), gr = vr / (32768.f * 32768.f);
    auto at = [&](uint32_t i, int c) { return (float)(st ? src[2 * i + c] : src[i]); };
    if (p.freq == kRate) { for (uint32_t i = 0; i < n; i++) push(p, at(i, 0) * gl, at(i, 1) * gr); return; }
    const double step = (double)p.freq / kRate;
    while (p.frac < n) {
        const uint32_t i = (uint32_t)p.frac; const float t = (float)(p.frac - i);
        const float l0 = i ? at(i - 1, 0) : p.last[0], r0 = i ? at(i - 1, 1) : p.last[1];
        push(p, (l0 + (at(i, 0) - l0) * t) * gl, (r0 + (at(i, 1) - r0) * t) * gr);
        p.frac += step;
    }
    p.frac -= n;
    p.last[0] = at(n - 1, 0), p.last[1] = at(n - 1, 1);
}
uint32_t queued(int id) { std::lock_guard<std::mutex> l(g_m); auto it = g_ports.find(id); return it == g_ports.end() ? 0 : (uint32_t)it->second.size; }
void silence() { g_silent = true; }
void pause(bool on) { g_silent = on; }
Stats stats() { std::lock_guard<std::mutex> l(g_m); return g_stats; }
}

