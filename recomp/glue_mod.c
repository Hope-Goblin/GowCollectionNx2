#include <stdlib.h>
__attribute__((visibility("hidden"))) arc_func *ARC_MOD(tab);
#ifdef ARC_STATIC /* every module in one program: prefixed entry points, one arc_mem */
#define ENT(x) ARC_MOD(x)
#define EXP
#else
#define ENT(x) x
#define EXP __attribute__((visibility("default")))
uint8_t *arc_mem;
static const arc_host_api *host;
void arc_import(arc_ctx *c, uint32_t nid, uint32_t stub) { host->import_call(c, nid, stub); }
void arc_dispatch_miss(arc_ctx *c, uint32_t t, uint32_t f) { host->dispatch_miss(c, t, f); }
void arc_trap(arc_ctx *c, uint32_t pc) { host->fatal(c, pc, "trap/bad jump table index"); __builtin_unreachable(); }
void arc_unimpl(arc_ctx *c, uint32_t pc) { host->fatal(c, pc, "breakpoint or untranslated instruction"); __builtin_unreachable(); }
#endif
#ifdef ARC_STATIC
extern void arc_static_bind(const arc_host_api *api, uint8_t *mem);
#endif
EXP int ENT(arc_bind)(const arc_host_api *api, uint8_t *mem) {
  if (!api || api->abi != ARC_HOST_ABI) return -1;
#ifdef ARC_STATIC
  arc_static_bind(api, mem);
#else
  host = api; arc_mem = mem;
#endif
  ARC_MOD(tab) = calloc(ARC_MOD(n), sizeof(arc_func));
  if (!ARC_MOD(tab)) return -2;
  for (unsigned i = 0; i < sizeof fns / sizeof *fns; i++) ARC_MOD(tab)[(fns[i].key - ARC_MOD(lo)) >> 1] = fns[i].fn;
  return 0;
}
EXP const arc_func_entry *ENT(arc_get_table)(unsigned *n) { *n = sizeof fns / sizeof *fns; return fns; }
EXP const char *ENT(arc_get_module_name)(void) { return info.name; }
EXP const arc_segment *ENT(arc_get_segments)(unsigned *n) { *n = sizeof segs / sizeof *segs; return segs; }
EXP const arc_module_info *ENT(arc_get_module)(void) { return &info; }
