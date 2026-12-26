// When the program breaks, crash.txt in the game's folder says where. kaiHEN shows nothing and log.txt just stops, so without
// this a crash leaves no trace. Two ways in: a CPU exception, and a library giving up (the renderer's, for one).
#include "nx.h"
#include <switch.h>
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <fcntl.h>
#include <string>
#include <unistd.h>
#ifndef VERSION
#define VERSION "dev"
#endif
extern "C" {
extern char _start[], __start__[], __end__[];
alignas(16) u8 __nx_exception_stack[0x20000];
u64 __nx_exception_stack_size = sizeof __nx_exception_stack;
}
namespace {
const std::string g_path = std::string("/switch/gow-nx-sw2") + (GOW == 2 ? "/gow2" : "/gow1") + "/crash.txt"; // made before anything can fail
int g_fd = -1;
std::atomic<bool> g_once{false};
void put(const char *fmt, ...) {
    char b[256];
    va_list a;
    va_start(a, fmt);
    const int n = std::vsnprintf(b, sizeof b, fmt, a);
    va_end(a);
    if (g_fd >= 0 && n > 0) (void)write(g_fd, b, std::min<size_t>(n, sizeof b - 1));
}
bool begin() {
    if (g_once.exchange(true)) return false; // a second fault, or one in here
    g_fd = open(g_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
    put("God of War %d, " VERSION ", %.3f s\n", GOW, armTicksToNs(armGetSystemTick()) / 1e9);
    return true;
}
// addresses of the program are written as gow+offset, for addr2line; those of game.bin and the rest as they are
void at(const char *what, u64 a) {
    const u64 start = (u64)_start, size = (u64)(__end__ - __start__);
    if (a >= start && a - start < size) put("%s gow+%llx\n", what, (unsigned long long)(a - start));
    else put("%s %016llx\n", what, (unsigned long long)a);
}
void chain(u64 fp) {
    for (int i = 0; i < 24 && fp && !(fp & 7); i++) {
        MemoryInfo m{};
        u32 page = 0;
        if (R_FAILED(svcQueryMemory(&m, &page, fp)) || !(m.perm & Perm_R) || fp + 16 > m.addr + m.size) break;
        const u64 *r = reinterpret_cast<const u64 *>(fp);
        if (!r[1]) break;
        at("  from", r[1]);
        if (r[0] <= fp) break;
        fp = r[0];
    }
}
void end() { if (g_fd >= 0) fsync(g_fd), close(g_fd), g_fd = -1; }
}
extern "C" {
void __libnx_exception_handler(ThreadExceptionDump *x) {
    if (!begin()) { nxp::closing_fault(); return; }
    put("CPU exception 0x%x, esr %08x, address %016llx\n", x->error_desc, x->esr, (unsigned long long)x->far.x);
    at("pc", x->pc.x), at("lr", x->lr.x);
    put("sp %016llx\n", (unsigned long long)x->sp.x);
    for (int i = 0; i < 29; i++) put("x%d %016llx%s", i, (unsigned long long)x->cpu_gprs[i].x, i % 4 == 3 ? "\n" : "  ");
    put("\n");
    chain(x->fp.x);
    end();
    nxp::closing_fault();
}
[[noreturn]] void __real_diagAbortWithResult(Result);
[[noreturn]] void __wrap_diagAbortWithResult(Result rc) {
    if (begin()) {
        put("a library stopped the program: 0x%x (module %u, description %u)\n", rc, R_MODULE(rc), R_DESCRIPTION(rc));
        at("called from", (u64)__builtin_return_address(0));
        chain((u64)__builtin_frame_address(0));
        end();
    }
    nxp::closing_fault();
    __real_diagAbortWithResult(rc);
}
}
