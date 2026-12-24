// The console's side of the version check: one HTTPS request, on a thread of its own, that nothing waits for.
// The kernel takes the pages of a service's buffer away from the program while a call lasts, so every buffer here lives in
// pages that belong to this thread alone. That is also why the name is looked up by hand and not with getaddrinfo, whose
// buffers share their pages with the rest of the heap.
#include "nx.h"
#include "nx_update.h"
#include "nx_roots.h"
#include <arpa/inet.h>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <malloc.h>
#include <netinet/in.h>
#include <poll.h>
#include <switch.h>
extern "C" {
#include <switch/services/sfdnsres.h>
}
#include <sys/socket.h>
#include <unistd.h>
namespace update {
namespace {
std::atomic<int> g_state{Off};
std::atomic<bool> g_leave{false};
News g_news;
std::string g_mark, g_mine;
char *g_io; // kPage bytes, page aligned
constexpr size_t kPage = 0x4000;
Thread g_thread;

void note(const char *what, uint32_t rc) { char b[96]; std::snprintf(b, sizeof b, "version check: %s (0x%x, errno %d)", what, rc, errno); nxp::boot_mark(b); }
bool late(uint64_t until) { return g_leave || armTicksToNs(armGetSystemTick()) > until; }

uint32_t look_up() { // network order; 0: not found
    char *name = g_io, *out = g_io + 0x1000;
    std::strcpy(name, kHost);
    std::memset(out, 0, 0x1000);
    u32 he = 0, er = 0, n = 0;
    const Result rc = sfdnsresGetHostByNameRequest(0, false, name, &he, &er, out, 0xF00, &n);
    if (R_FAILED(rc) || he || n < 13 || n > 0xF00) { note("name not found", rc); return 0; }
    const char *p = out + std::strlen(out) + 1, *const end = out + n;
    auto u32be = [&](uint32_t &v) { if (end - p < 4) return false; std::memcpy(&v, p, 4), v = ntohl(v), p += 4; return true; };
    uint32_t k = 0;
    if (p >= end || !u32be(k)) return 0;
    while (k--) { if (p >= end) return 0; p += std::strlen(p) + 1; }
    if (end - p < 4) return 0;
    p += 4; // kind and length: always IPv4 here
    if (!u32be(k) || !k || end - p < 4) return 0;
    uint32_t a;
    std::memcpy(&a, p, 4);
    return ntohl(a); // the service turns the bytes round once more than it should
}
int dial(uint32_t ip, uint64_t until) {
    const int s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s < 0) { note("no socket", 0); return -1; }
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    sockaddr_in a{};
    a.sin_family = AF_INET, a.sin_port = htons(443), a.sin_addr.s_addr = ip;
    bool ok = connect(s, (sockaddr *)&a, sizeof a) == 0;
    if (!ok && errno == EINPROGRESS)
        while (!ok && !late(until)) {
            pollfd f{s, POLLOUT, 0};
            const int r = poll(&f, 1, 200);
            if (r < 0) break;
            if (r) { int e = 0; socklen_t l = sizeof e; if (getsockopt(s, SOL_SOCKET, SO_ERROR, &e, &l) || e) break; ok = true; }
        }
    if (!ok) { note("no answer", 0); close(s); return -1; }
    return s;
}
bool again(Result rc) { return rc == MAKERESULT(123, 204); } // the ssl service's "would block"
template <class F> Result keep(uint64_t until, F f) {
    Result rc;
    while (again(rc = f()) && !late(until)) svcSleepThread(20000000);
    return rc;
}
bool ask(std::string &all, uint64_t until) {
    const uint32_t ip = look_up();
    if (!ip || late(until)) return false;
    const int s = dial(ip, until);
    if (s < 0) return false;
    SslContext ctx;
    SslConnection c;
    bool ok = false;
    Result rc = sslCreateContext(&ctx, SslVersion_Auto);
    if (R_FAILED(rc)) { note("no secure context", rc); close(s); return false; }
    for (const char *r : kRoots) { u64 id; const size_t n = std::strlen(r); if (n < kPage) std::memcpy(g_io, r, n), sslContextImportServerPki(&ctx, g_io, (u32)n, SslCertificateFormat_Pem, &id); }
    rc = sslContextCreateConnection(&ctx, &c);
    if (R_SUCCEEDED(rc)) {
        int other = -1;
        rc = sslConnectionSetOption(&c, SslOptionType_DoNotCloseSocket, true);
        if (R_SUCCEEDED(rc)) { errno = 0; const int r = socketSslConnectionSetSocketDescriptor(&c, s); other = r; if (r < 0 && errno != ENOENT) rc = MAKERESULT(Module_Libnx, LibnxError_IoError); }
        if (R_SUCCEEDED(rc)) std::strcpy(g_io, kHost), rc = sslConnectionSetHostName(&c, g_io, (u32)std::strlen(kHost));
        if (R_SUCCEEDED(rc)) rc = sslConnectionSetVerifyOption(&c, SslVerifyOption_PeerCa | SslVerifyOption_HostName);
        if (R_SUCCEEDED(rc)) rc = sslConnectionSetIoMode(&c, SslIoMode_NonBlocking);
        if (R_SUCCEEDED(rc)) rc = keep(until, [&] { return sslConnectionDoHandshake(&c, nullptr, nullptr, nullptr, 0); });
        if (R_SUCCEEDED(rc)) {
            const int n = std::snprintf(g_io, kPage, "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: GowCollectionNx2\r\nConnection: close\r\n\r\n", kPath, kHost);
            u32 done = 0;
            rc = keep(until, [&] { return sslConnectionWrite(&c, g_io, (u32)n, &done); });
            if (R_SUCCEEDED(rc) && done == (u32)n) {
                ok = true;
                while (all.size() < 16384 && !late(until)) { // the file is a few lines: more than this is something else
                    u32 got = 0;
                    if (R_FAILED(keep(until, [&] { return sslConnectionRead(&c, g_io, kPage, &got); })) || !got) break;
                    all.append(g_io, got);
                }
            }
        }
        if (R_FAILED(rc)) note("the secure connection did not work", rc);
        sslConnectionClose(&c);
        if (other >= 0) close(other);
    } else note("no secure connection", rc);
    sslContextClose(&ctx);
    close(s);
    return ok;
}
void work(void *) {
    const uint64_t until = armTicksToNs(armGetSystemTick()) + 15000000000ull;
    int r = Failed;
    bool online = false;
    Result rc = nifmInitialize(NifmServiceType_User);
    if (R_SUCCEEDED(rc)) {
        NifmInternetConnectionType t;
        NifmInternetConnectionStatus st;
        u32 bars;
        rc = nifmGetInternetConnectionStatus(&t, &bars, &st);
        online = R_SUCCEEDED(rc) && st == NifmInternetConnectionStatus_Connected;
        nifmExit();
    }
    if (!online) note("the console is not online", rc);
    else if (!g_leave) {
        // never closed: the console does not give the memory of a service back while the program lives (see nx_main.cpp)
        static const bool up = [] { const Result e = socketInitializeDefault(); if (R_FAILED(e)) note("no network", e); return R_SUCCEEDED(e); }();
        if (up && !g_leave && R_SUCCEEDED(rc = sslInitialize(1))) {
            std::string all, body;
            News n;
            if (ask(all, until)) {
                if (!answer(all, body) || !parse(body, n)) note("the page is not there, or is not what it should be", 0);
                else if (compare(g_mine, n.version) < 0) g_news = n, r = Newer, note(("there is " + n.version).c_str(), 0);
                else r = Same, note("up to date", 0);
            }
            sslExit();
        }
    }
    if (!g_leave) std::remove(g_mark.c_str());
    g_state = r;
}
}
void start(const std::string &dir, const char *mine) {
    static bool asked = false; // once each time the program runs, whatever comes of it
    if (asked || g_leave) return;
    asked = true;
    if (!g_io && !(g_io = static_cast<char *>(memalign(0x1000, kPage)))) { g_state = Failed; return; }
    g_mark = dir + "/update.mark", g_mine = mine;
    if (std::FILE *f = std::fopen(g_mark.c_str(), "w")) std::fclose(f);
    g_state = Looking;
    if (R_FAILED(threadCreate(&g_thread, work, nullptr, nullptr, 0x10000, 0x3B, -2)) || R_FAILED(threadStart(&g_thread))) g_state = Failed, std::remove(g_mark.c_str());
}
void leave() { if (g_state == Looking) std::remove(g_mark.c_str()); g_leave = true; }
State state() { return (State)g_state.load(); }
const News &news() { return g_news; }
bool stopped_last_time(const std::string &dir) {
    const std::string m = dir + "/update.mark";
    std::FILE *f = std::fopen(m.c_str(), "r");
    if (!f) return false;
    std::fclose(f), std::remove(m.c_str());
    return true;
}
}
