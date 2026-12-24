/* armrecomp's instruction helpers on vitart's arc_ctx. Generated part: soyjxck/vitarecomp (MIT). */
#pragma once
#include "arc.h"
#include <math.h>
#include <string.h>
#define r0 (C->r[0])
#define r1 (C->r[1])
#define r2 (C->r[2])
#define r3 (C->r[3])
#define r4 (C->r[4])
#define r5 (C->r[5])
#define r6 (C->r[6])
#define r7 (C->r[7])
#define r8 (C->r[8])
#define r9 (C->r[9])
#define r10 (C->r[10])
#define r11 (C->r[11])
#define r12 (C->r[12])
#define sp (C->r[13])
#define lr (C->r[14])
#define flag_n (C->n)
#define flag_z (C->z)
#define flag_c (C->c)
#define flag_v (C->v)
#define flag_ge (C->ge)
#define fpscr_n (C->fpn)
#define fpscr_z (C->fpz)
#define fpscr_c (C->fpc)
#define fpscr_v (C->fpv)
#define vfp_s ((vfp_reg *)C->d)
static inline uint32_t vita_read32(arc_ctx *restrict C, uint32_t a) { (void)C; return ARC_LW(a); }
static inline uint16_t vita_read16(arc_ctx *restrict C, uint32_t a) { (void)C; return (uint16_t)ARC_LHU(a); }
static inline uint8_t vita_read8(arc_ctx *restrict C, uint32_t a) { (void)C; return (uint8_t)ARC_LBU(a); }
static inline void vita_write32(arc_ctx *restrict C, uint32_t a, uint32_t v) { (void)C; ARC_SW(a, v); }
static inline void vita_write16(arc_ctx *restrict C, uint32_t a, uint32_t v) { (void)C; ARC_SH(a, v); }
static inline void vita_write8(arc_ctx *restrict C, uint32_t a, uint32_t v) { (void)C; ARC_SB(a, v); }
#define vita_back_edge() ((void)0)
#define vita_spin_wait(a) __asm__ volatile("" ::: "memory")
#define vita_tls_base() (C->tpidruro)
