#include "nx.h"
#include <cstring>
#define D(m) extern "C" { int m##_arc_bind(const void *, uint8_t *); const arc_func_entry *m##_arc_get_table(unsigned *); \
    const arc_segment *m##_arc_get_segments(unsigned *); const arc_module_info *m##_arc_get_module(void); }
#define R(m) {#m, m##_arc_bind, m##_arc_get_table, m##_arc_get_segments, m##_arc_get_module},
#if GOW == 2
#define DG D(gow2)
#define RG R(gow2)
#else
#define DG D(gow1)
#define RG R(gow1)
#endif
DG D(libc) D(libfios2)
namespace nxp {
static const StaticModule g_mods[] = {RG R(libc) R(libfios2)};
const StaticModule *find_module(const char *n) { for (auto &m : g_mods) if (!std::strcmp(m.name, n)) return &m; return nullptr; }
}
// what the recompiled modules call (one copy for all three)
extern "C" {
#include "arc_host.h"
uint8_t *arc_mem;
static const arc_host_api *host;
void arc_static_bind(const arc_host_api *api, uint8_t *mem) { host = api, arc_mem = mem; }
void arc_import(arc_ctx *c, uint32_t nid, uint32_t stub) { host->import_call(c, nid, stub); }
void arc_dispatch_miss(arc_ctx *c, uint32_t t, uint32_t f) { host->dispatch_miss(c, t, f); }
void arc_trap(arc_ctx *c, uint32_t pc) { host->fatal(c, pc, "trap/bad jump table index"); __builtin_unreachable(); }
void arc_unimpl(arc_ctx *c, uint32_t pc) { host->fatal(c, pc, "breakpoint or untranslated instruction"); __builtin_unreachable(); }
}
