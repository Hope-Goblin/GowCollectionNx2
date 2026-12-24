static inline void vfp_cmp_flags_(arc_ctx *restrict C, int lt, int eq, int un) {
  C->fpn = lt; C->fpz = eq; C->fpc = !lt; C->fpv = un; }
static inline void vfp_cmp_f32(arc_ctx *restrict C, float a, float b) { vfp_cmp_flags_(C, a < b, a == b, (a != a) | (b != b)); }
static inline void vfp_cmp_f64(arc_ctx *restrict C, double a, double b) { vfp_cmp_flags_(C, a < b, a == b, (a != a) | (b != b)); }
static inline void vfp_mrs_apsr(arc_ctx *restrict C) { flag_n = fpscr_n; flag_z = fpscr_z; flag_c = fpscr_c; flag_v = fpscr_v; }
/* lane helpers for the instructions armrecomp leaves out */
static inline int32_t xl_s(uint64_t d, int i, int n) { return (int32_t)((int64_t)(d << (64 - n - i * n)) >> (64 - n)); }
static inline uint32_t xl_u(uint64_t d, int i, int n) { return (uint32_t)((d >> (i * n)) & ((1ull << n) - 1)); }
#define XQ(k) (C->d[k])
