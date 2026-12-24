// The head of a game file (gameN.bin): what the port needs to find in it, and the calls the game's code makes to the port.
// Linked with the recompiled modules by scripts/gamefile.sh into one image without a single unresolved name. Nothing in the
// image is written once it is mapped as code: the port fills the variables below before that.
#include "arc_host.h"
#include "game_file.h"
uint8_t *arc_mem;
const arc_host_api *gf_host;
void arc_import(arc_ctx *c, uint32_t nid, uint32_t stub) { gf_host->import_call(c, nid, stub); }
void arc_dispatch_miss(arc_ctx *c, uint32_t t, uint32_t f) { gf_host->dispatch_miss(c, t, f); }
void arc_trap(arc_ctx *c, uint32_t pc) { gf_host->fatal(c, pc, "trap/bad jump table index"); __builtin_unreachable(); }
void arc_unimpl(arc_ctx *c, uint32_t pc) { gf_host->fatal(c, pc, "breakpoint or untranslated instruction"); __builtin_unreachable(); }
// the static build's way in, which the port does not use here
void *calloc(unsigned long n, unsigned long s) { (void)n, (void)s; return 0; }
void arc_static_bind(const arc_host_api *a, uint8_t *m) { (void)a, (void)m; }
#define DECL(m) extern arc_func *m##_tab; extern const uint32_t m##_lo, m##_n; const arc_func_entry *m##_arc_get_table(unsigned *); \
    const arc_segment *m##_arc_get_segments(unsigned *); const arc_module_info *m##_arc_get_module(void);
#define MOD(m) {#m, &m##_tab, &m##_lo, &m##_n, m##_arc_get_table, m##_arc_get_segments, m##_arc_get_module}
#if GOW == 2
DECL(gow2)
#define MAIN MOD(gow2)
#else
DECL(gow1)
#define MAIN MOD(gow1)
#endif
DECL(libc) DECL(libfios2)
__attribute__((section(".gf_head"), used)) struct gf_head gf_head = {&arc_mem, &gf_host, {MAIN, MOD(libc), MOD(libfios2)}};
