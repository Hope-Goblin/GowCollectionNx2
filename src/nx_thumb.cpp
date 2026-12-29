// Runs a function of the game straight from its own ARM code, one instruction at a time.
// The translator follows a jump table only when it can tell its length. It misses the length when the index is copied and the
// copy is the one compared (`adds r1, r2, #0; cmp r1, #22; bhi; tbh [pc, r2]`): it leaves a stop there, and never sees the
// functions that only that table leads to. God of War's save screen is one; the lists of errors of a failed save (both games)
// and of a failed read (libfios2) are others, their index bounded by comparisons made long before. nx_game.cpp sends those
// functions here; what they call goes back to the translated code wherever there is some.
#include "nx_thumb.h"
#include <cmath>
#include <cstring>
namespace nxp {
namespace {
ThumbHost H;
struct Cpu {
    arc_ctx *c;
    uint32_t pc = 0; // of the instruction being run
    uint32_t *r;
    uint32_t ld(uint32_t a, int n) const { uint32_t v = 0; std::memcpy(&v, H.mem + a, n); return v; }
    void st(uint32_t a, uint32_t v, int n) const { std::memcpy(H.mem + a, &v, n); }
    uint32_t get(int i) const { return i == 15 ? pc + 4 : r[i]; }
    void nz(uint32_t v) { c->n = v >> 31, c->z = v == 0; }
    uint32_t add(uint32_t a, uint32_t b, uint32_t in, bool s) {
        const uint64_t w = (uint64_t)a + b + in;
        const uint32_t v = (uint32_t)w;
        if (s) nz(v), c->c = (uint32_t)(w >> 32), c->v = (~(a ^ b) & (a ^ v)) >> 31;
        return v;
    }
    bool cond(uint32_t k) const {
        bool t = true;
        switch (k >> 1) {
        case 0: t = c->z; break;
        case 1: t = c->c; break;
        case 2: t = c->n; break;
        case 3: t = c->v; break;
        case 4: t = c->c && !c->z; break;
        case 5: t = c->n == c->v; break;
        case 6: t = c->n == c->v && !c->z; break;
        default: return true;
        }
        return t != (bool)(k & 1);
    }
    // immediate shift; `carry` comes in as the flag and leaves as the bit shifted out
    static uint32_t shift(uint32_t v, uint32_t type, uint32_t n, uint32_t &carry) {
        if (type == 0) { if (!n) return v; carry = v >> (32 - n) & 1; return v << n; }
        if (type == 3) { if (!n) { const uint32_t o = carry; carry = v & 1; return v >> 1 | o << 31; } carry = v >> (n - 1) & 1; return v >> n | v << (32 - n); }
        if (!n) n = 32;
        carry = n == 32 ? v >> 31 : v >> (n - 1) & 1;
        if (type == 1) return n == 32 ? 0 : v >> n;
        return (uint32_t)((int32_t)v >> (n == 32 ? 31 : n));
    }
    static uint32_t shift_reg(uint32_t v, uint32_t type, uint32_t n, uint32_t &carry) {
        n &= 0xFF;
        if (!n) return v;
        if (type == 3) { n &= 31; if (!n) { carry = v >> 31; return v; } return shift(v, 3, n, carry); }
        if (n < 32) return shift(v, type, n, carry);
        if (type == 2) { carry = v >> 31; return (uint32_t)((int32_t)v >> 31); }
        carry = n > 32 ? 0 : type == 0 ? v & 1 : v >> 31;
        return 0;
    }
    // the data processing of the 32-bit forms; false when it is not one of them
    bool alu(uint32_t op, uint32_t rn, uint32_t rd, uint32_t b, uint32_t carry, bool s) {
        const uint32_t a = rn == 15 ? 0 : r[rn];
        uint32_t v;
        bool logic = true, keep = true;
        switch (op) {
        case 0: v = a & b, keep = rd != 15; break;                    // and, tst
        case 1: v = a & ~b; break;                                    // bic
        case 2: v = rn == 15 ? b : a | b; break;                      // orr, mov
        case 3: v = rn == 15 ? ~b : a | ~b; break;                    // orn, mvn
        case 4: v = a ^ b, keep = rd != 15; break;                    // eor, teq
        case 8: v = add(a, b, 0, s), logic = false, keep = rd != 15; break;   // add, cmn
        case 10: v = add(a, b, c->c, s), logic = false; break;        // adc
        case 11: v = add(a, ~b, c->c, s), logic = false; break;       // sbc
        case 13: v = add(a, ~b, 1, s), logic = false, keep = rd != 15; break; // sub, cmp
        case 14: v = add(~a, b, 1, s), logic = false; break;          // rsb
        default: return false;
        }
        if (rn == 15 && op != 2 && op != 3) return false;
        if (logic && s) nz(v), c->c = carry;
        if (keep) { if (rd == 15) return false; r[rd] = v; }
        return true;
    }
    float f(uint32_t s) const { float v; std::memcpy(&v, (const uint8_t *)c->d + 4 * s, 4); return v; }
    void f(uint32_t s, float v) { std::memcpy((uint8_t *)c->d + 4 * s, &v, 4); }
    uint32_t &word(uint32_t s) { return reinterpret_cast<uint32_t *>(c->d)[s]; }

    void call(uint32_t to) {
        r[14] = pc + 4 | 1;
        if (const arc_func fn = H.find(to)) fn(c);
        else thumb_run(c, to);
    }
    void run(uint32_t entry);
    const char *wide(uint32_t h1, uint32_t h2, uint32_t &next, bool &done);
    const char *vfp(uint32_t h1, uint32_t h2);
};

const char *Cpu::vfp(uint32_t h1, uint32_t h2) {
    static const char *const no = "a VFP instruction the save code was not known to use";
    if ((h2 & 0x0F00) != 0x0A00) return no; // single precision only
    const uint32_t w = h1 << 16 | h2, rt = h2 >> 12, sd = (h2 >> 12) << 1 | (h1 >> 6 & 1), sn = (h1 & 15) << 1 | (h2 >> 7 & 1), sm = (h2 & 15) << 1 | (h2 >> 5 & 1);
    if ((h1 & 0xFF20) == 0xED00) { // vldr, vstr
        const uint32_t rn = h1 & 15, base = rn == 15 ? (pc + 4) & ~3u : r[rn], at = h1 & 0x80 ? base + (h2 & 255) * 4 : base - (h2 & 255) * 4;
        if (h1 & 0x10) word(sd) = ld(at, 4); else st(at, word(sd), 4);
        return nullptr;
    }
    if (w == 0xEEF1FA10) { c->n = c->fpn, c->z = c->fpz, c->c = c->fpc, c->v = c->fpv; return nullptr; } // vmrs apsr_nzcv, fpscr
    if ((h1 & 0xFFE0) == 0xEE00 && (h2 & 0x7F) == 0x10) { if (h1 & 0x10) r[rt] = word(sn); else word(sn) = get(rt); return nullptr; }
    if ((h1 & 0xFF80) == 0xEE00 || (h1 & 0xFF80) == 0xEE80) {
        if (h2 & 0x10) return no;
        const uint32_t op = (h1 >> 7 & 1) << 3 | (h1 >> 4 & 3) << 1 | (h2 >> 6 & 1);
        if (op == 4) f(sd, f(sn) * f(sm));
        else if (op == 6) f(sd, f(sn) + f(sm));
        else if (op == 7) f(sd, f(sn) - f(sm));
        else if (op == 8) f(sd, f(sn) / f(sm));
        else if ((op & 0xE) == 0xE && (h2 & 0x40)) {
            const uint32_t k = h1 & 15, t = h2 >> 7 & 1;
            if (k == 0) word(sd) = t ? word(sm) & 0x7FFFFFFF : word(sm);
            else if (k == 1 && !t) word(sd) = word(sm) ^ 0x80000000;
            else if (k == 4 || k == 5) {
                const float a = f(sd), b = k == 5 ? 0.f : f(sm);
                const bool u = std::isnan(a) || std::isnan(b);
                c->fpn = !u && a < b, c->fpz = !u && a == b, c->fpc = u || a >= b, c->fpv = u;
            } else return no;
        } else return no;
        return nullptr;
    }
    return no;
}

const char *Cpu::wide(uint32_t h1, uint32_t h2, uint32_t &next, bool &done) {
    static const char *const no = "an instruction the save code was not known to use";
    const uint32_t rn = h1 & 15, rt = h2 >> 12, rd = h2 >> 8 & 15, rm = h2 & 15;
    if ((h1 & 0xEF00) == 0xEE00 || (h1 & 0xFE00) == 0xEC00) return (h1 & 0x1000) ? no : vfp(h1, h2);
    if ((h1 & 0xFE40) == 0xE800) { // several registers
        const uint32_t op = h1 >> 7 & 3;
        if (op != 1 && op != 2 || rn == 15) return no;
        const uint32_t n = __builtin_popcount(h2) * 4;
        uint32_t at = op == 1 ? r[rn] : r[rn] - n;
        const uint32_t end = op == 1 ? r[rn] + n : r[rn] - n;
        const bool load = h1 & 0x10;
        if (load && (h1 & 0x20)) r[rn] = end;
        uint32_t to = 0;
        for (int i = 0; i < 16; i++) if (h2 >> i & 1) {
            if (!load) st(at, r[i], 4);
            else if (i == 15) to = ld(at, 4);
            else r[i] = ld(at, 4);
            at += 4;
        }
        if (!load && (h1 & 0x20)) r[rn] = end;
        if (load && h2 >> 15) done = true, r[15] = to;
        return nullptr;
    }
    if ((h1 & 0xFFF0) == 0xE8D0 && (h2 & 0xFFE0) == 0xF000) { // the jump tables
        const uint32_t base = get(rn), i = r[rm];
        next = pc + 4 + 2 * (h2 & 0x10 ? ld(base + 2 * i, 2) : ld(base + i, 1));
        return nullptr;
    }
    if ((h1 & 0xFE40) == 0xE840 && (h1 & 0x0120)) { // ldrd, strd
        const uint32_t base = rn == 15 ? (pc + 4) & ~3u : r[rn], off = (h2 & 255) * 4, moved = h1 & 0x80 ? base + off : base - off, at = h1 & 0x100 ? moved : base;
        if (h1 & 0x10) { const uint32_t a = ld(at, 4), b = ld(at + 4, 4); if (h1 & 0x20) r[rn] = moved; r[rt] = a, r[rd] = b; }
        else { st(at, r[rt], 4), st(at + 4, r[rd], 4); if (h1 & 0x20) r[rn] = moved; }
        return nullptr;
    }
    if ((h1 & 0xFE00) == 0xEA00) { // a register, shifted
        uint32_t carry = c->c;
        const uint32_t b = shift(r[rm], h2 >> 4 & 3, (h2 >> 12 & 7) << 2 | (h2 >> 6 & 3), carry);
        return alu(h1 >> 5 & 15, rn, rd, b, carry, h1 & 0x10) ? nullptr : no;
    }
    if ((h1 & 0xF800) == 0xF000 && !(h2 & 0x8000)) {
        const uint32_t i12 = (h1 >> 10 & 1) << 11 | (h2 >> 12 & 7) << 8 | (h2 & 255);
        if (!(h1 & 0x200)) { // a modified immediate
            uint32_t carry = c->c, b = i12 & 255;
            if (i12 >> 10) { const uint32_t n = i12 >> 7, k = 0x80 | (i12 & 127); b = k >> n | k << (32 - n), carry = b >> 31; }
            else if (i12 >> 8 == 1) b |= b << 16;
            else if (i12 >> 8 == 2) b = b << 8 | b << 24;
            else if (i12 >> 8 == 3) b *= 0x01010101;
            return alu(h1 >> 5 & 15, rn, rd, b, carry, h1 & 0x10) ? nullptr : no;
        }
        const uint32_t i16 = rn << 12 | i12, a = rn == 15 ? (pc + 4) & ~3u : r[rn], lsb = (h2 >> 12 & 7) << 2 | (h2 >> 6 & 3), w = h2 & 31;
        switch (h1 >> 4 & 31) {
        case 0: r[rd] = a + i12; break;
        case 4: r[rd] = i16; break;
        case 10: r[rd] = a - i12; break;
        case 12: r[rd] = (r[rd] & 0xFFFF) | i16 << 16; break;
        case 20: r[rd] = (uint32_t)((int32_t)(r[rn] << (31 - w - lsb)) >> (31 - w)); break;
        case 22: { if (w < lsb) return no; const uint32_t m = (0xFFFFFFFFu >> (31 - (w - lsb))) << lsb; r[rd] = (r[rd] & ~m) | (rn == 15 ? 0 : r[rn] << lsb & m); break; }
        case 28: r[rd] = r[rn] >> lsb & 0xFFFFFFFFu >> (31 - w); break;
        default: return no;
        }
        return nullptr;
    }
    if ((h1 & 0xF800) == 0xF000) { // jumps and calls
        const uint32_t s = h1 >> 10 & 1, j1 = h2 >> 13 & 1, j2 = h2 >> 11 & 1;
        if (!(h2 & 0x5000)) {
            const uint32_t k = h1 >> 6 & 15;
            if (k >= 14) return (h1 == 0xF3AF || h1 == 0xF3BF) ? nullptr : no; // nop.w, barriers
            const uint32_t o = (s ? 0xFFF00000u : 0) | j2 << 19 | j1 << 18 | (h1 & 63) << 12 | (h2 & 0x7FF) << 1;
            if (cond(k)) next = pc + 4 + o;
            return nullptr;
        }
        const uint32_t o = (s ? 0xFF000000u : 0) | (j1 ^ s ^ 1) << 23 | (j2 ^ s ^ 1) << 22 | (h1 & 0x3FF) << 12 | (h2 & 0x7FF) << 1;
        if ((h2 & 0x5000) == 0x1000) { next = pc + 4 + o; return nullptr; } // b.w
        if (h2 & 0x1000) { call(pc + 4 + o | 1); return nullptr; }           // bl
        const uint32_t to = ((pc + 4) & ~3u) + (o & ~3u);                   // blx: always a call to the system or a library
        r[14] = pc + 4 | 1;
        if (!H.import(c, to)) { const arc_func fn = H.find(to); if (!fn) return "a call to ARM code that was not translated"; fn(c); }
        return nullptr;
    }
    if ((h1 & 0xFE00) == 0xF800) { // one register
        const uint32_t size = h1 >> 5 & 3, bytes = 1u << size;
        const bool load = h1 & 0x10, sign = h1 & 0x100;
        if (size == 3 || rt == 15 && (load ? size != 2 : true)) return load && rt == 15 ? nullptr : no; // (pld)
        uint32_t at, back = 0;
        bool wb = false;
        if (rn == 15) { if (!load) return no; at = (pc + 4 & ~3u) + (h1 & 0x80 ? (h2 & 0xFFF) : 0u - (h2 & 0xFFF)); }
        else if (h1 & 0x80) at = r[rn] + (h2 & 0xFFF);
        else if (h2 & 0x800) {
            const uint32_t moved = h2 & 0x200 ? r[rn] + (h2 & 255) : r[rn] - (h2 & 255);
            at = h2 & 0x400 ? moved : r[rn], back = moved, wb = h2 & 0x100;
        } else at = r[rn] + (r[rm] << (h2 >> 4 & 3));
        if (!load) { const uint32_t v = r[rt]; st(at, v, bytes); if (wb) r[rn] = back; return nullptr; }
        uint32_t v = ld(at, bytes);
        if (sign) v = bytes == 1 ? (uint32_t)(int8_t)v : (uint32_t)(int16_t)v;
        if (wb) r[rn] = back;
        if (rt == 15) done = true, r[15] = v; else r[rt] = v;
        return rt == 15 && !(rn == 13 && wb) ? no : nullptr;
    }
    if ((h1 & 0xFF80) == 0xFA00 && (h2 & 0xF0F0) == 0xF000) { // shifts by a register
        uint32_t carry = c->c;
        const uint32_t v = shift_reg(r[rn], h1 >> 5 & 3, r[rm], carry);
        r[rd] = v;
        if (h1 & 0x10) nz(v), c->c = carry;
        return nullptr;
    }
    if ((h1 & 0xFF80) == 0xFA00 && (h2 & 0xF080) == 0xF080) { // sxth, uxth, sxtb, uxtb and their additions
        const uint32_t k = h1 >> 4 & 7, n = (h2 >> 4 & 3) * 8, x = n ? r[rm] >> n | r[rm] << (32 - n) : r[rm];
        uint32_t v;
        if (k == 0) v = (uint32_t)(int16_t)x; else if (k == 1) v = x & 0xFFFF; else if (k == 4) v = (uint32_t)(int8_t)x; else if (k == 5) v = x & 0xFF; else return no;
        r[rd] = v + (rn == 15 ? 0 : r[rn]);
        return nullptr;
    }
    if ((h1 & 0xFFF0) == 0xFB00 && !(h2 & 0xE0)) { // mul, mla, mls
        const uint32_t m = r[rn] * r[rm];
        r[rd] = h2 & 0x10 ? r[rt] - m : rt == 15 ? m : r[rt] + m;
        return nullptr;
    }
    if ((h1 & 0xFFD0) == 0xFB80 && !(h2 & 0xF0)) { // smull, umull
        const uint64_t m = h1 & 0x20 ? (uint64_t)r[rn] * r[rm] : (uint64_t)((int64_t)(int32_t)r[rn] * (int32_t)r[rm]);
        r[rt] = (uint32_t)m, r[rd] = (uint32_t)(m >> 32);
        return nullptr;
    }
    return no;
}

void Cpu::run(uint32_t entry) {
    static const char *const no = "an instruction the save code was not known to use";
    uint32_t it = 0, first = 0; // what is left of an IT block: the mask, and the condition's upper bits
    pc = entry & ~1u;
    for (;;) {
        const uint32_t h = ld(pc, 2);
        const bool two = h >> 11 >= 0x1D;
        uint32_t next = pc + (two ? 4 : 2);
        bool done = false;
        const char *bad = nullptr;
        const bool in = it & 15;
        bool go = true;
        if (in) go = cond(first << 1 | (it >> 4 & 1)), it = (it << 1) & 31, it = it & 15 ? it : 0;
        const bool s = !in; // the short forms set the flags outside an IT block
        const uint32_t a = h & 7, b = h >> 3 & 7, d = h >> 6 & 7, i5 = h >> 6 & 31, t = h >> 8 & 7, i8 = h & 255;
        if (!go) {}
        else if (two) bad = wide(h, ld(pc + 2, 2), next, done);
        else switch (h >> 11) {
        case 0: case 1: case 2: { uint32_t carry = c->c; const uint32_t v = shift(r[b], h >> 11, i5, carry); r[a] = v; if (s) nz(v), c->c = carry; break; }
        case 3: { const uint32_t y = h & 0x400 ? d : r[d]; r[a] = h & 0x200 ? add(r[b], ~y, 1, s) : add(r[b], y, 0, s); break; }
        case 4: r[t] = i8; if (s) nz(i8); break;
        case 5: add(r[t], ~i8, 1, true); break;
        case 6: r[t] = add(r[t], i8, 0, s); break;
        case 7: r[t] = add(r[t], ~i8, 1, s); break;
        case 8:
            if (!(h & 0x400)) {
                const uint32_t x = r[a], y = r[b], op = h >> 6 & 15;
                uint32_t v = 0, carry = c->c;
                bool keep = true, logic = true;
                switch (op) {
                case 0: v = x & y; break;
                case 1: v = x ^ y; break;
                case 2: v = shift_reg(x, 0, y, carry); break;
                case 3: v = shift_reg(x, 1, y, carry); break;
                case 4: v = shift_reg(x, 2, y, carry); break;
                case 5: v = add(x, y, c->c, s), logic = false; break;
                case 6: v = add(x, ~y, c->c, s), logic = false; break;
                case 7: v = shift_reg(x, 3, y, carry); break;
                case 8: v = x & y, keep = false; break;
                case 9: v = add(~y, 0, 1, s), logic = false; break;
                case 10: add(x, ~y, 1, true), keep = logic = false; break;
                case 11: add(x, y, 0, true), keep = logic = false; break;
                case 12: v = x | y; break;
                case 13: v = x * y; break;
                case 14: v = x & ~y; break;
                case 15: v = ~y; break;
                }
                if (logic && (s || op == 8)) nz(v), c->c = carry;
                if (keep) r[a] = v;
            } else {
                const uint32_t rd = a | (h >> 4 & 8), rm = h >> 3 & 15, y = get(rm);
                switch (h >> 8 & 3) {
                case 0: if (rd == 15) bad = no; else r[rd] += y; break;
                case 1: add(get(rd), ~y, 1, true); break;
                case 2: if (rd == 15) bad = no; else r[rd] = y; break;
                case 3:
                    if (h & 0x80) { // blx
                        r[14] = pc + 2 | 1;
                        const arc_func fn = H.find(y);
                        if (fn) fn(c); else if (!H.import(c, y & ~1u)) { if (y & 1) thumb_run(c, y); else bad = "a call to ARM code that was not translated"; }
                    } else if (rm == 14) done = true, r[15] = y; // bx lr
                    else { if (const arc_func fn = H.find(y)) fn(c); else if (!H.import(c, y & ~1u)) thumb_run(c, y); return; }
                    break;
                }
            }
            break;
        case 9: r[t] = ld((pc + 4 & ~3u) + i8 * 4, 4); break;
        case 10: case 11: {
            const uint32_t at = r[b] + r[d];
            switch (h >> 9 & 7) {
            case 0: st(at, r[a], 4); break;
            case 1: st(at, r[a], 2); break;
            case 2: st(at, r[a], 1); break;
            case 3: r[a] = (uint32_t)(int8_t)ld(at, 1); break;
            case 4: r[a] = ld(at, 4); break;
            case 5: r[a] = ld(at, 2); break;
            case 6: r[a] = ld(at, 1); break;
            case 7: r[a] = (uint32_t)(int16_t)ld(at, 2); break;
            }
            break;
        }
        case 12: st(r[b] + i5 * 4, r[a], 4); break;
        case 13: r[a] = ld(r[b] + i5 * 4, 4); break;
        case 14: st(r[b] + i5, r[a], 1); break;
        case 15: r[a] = ld(r[b] + i5, 1); break;
        case 16: st(r[b] + i5 * 2, r[a], 2); break;
        case 17: r[a] = ld(r[b] + i5 * 2, 2); break;
        case 18: st(r[13] + i8 * 4, r[t], 4); break;
        case 19: r[t] = ld(r[13] + i8 * 4, 4); break;
        case 20: r[t] = (pc + 4 & ~3u) + i8 * 4; break;
        case 21: r[t] = r[13] + i8 * 4; break;
        case 22: case 23:
            if ((h & 0xFF00) == 0xB000) r[13] += h & 0x80 ? 0u - (h & 127) * 4 : (h & 127) * 4;
            else if ((h & 0xF500) == 0xB100) { if ((r[a] != 0) == (bool)(h & 0x800)) next = pc + 4 + (h >> 9 & 1) * 64 + (h >> 3 & 31) * 2; }
            else if ((h & 0xFF00) == 0xB200) { const uint32_t v = r[b]; r[a] = (h >> 6 & 3) == 0 ? (uint32_t)(int16_t)v : (h >> 6 & 3) == 1 ? (uint32_t)(int8_t)v : (h >> 6 & 3) == 2 ? v & 0xFFFF : v & 0xFF; }
            else if ((h & 0xFE00) == 0xB400) { // push
                const uint32_t list = i8 | (h & 0x100 ? 0x4000 : 0);
                uint32_t at = r[13] - 4 * __builtin_popcount(list);
                r[13] = at;
                for (int i = 0; i < 15; i++) if (list >> i & 1) st(at, r[i], 4), at += 4;
            } else if ((h & 0xFE00) == 0xBC00) { // pop
                uint32_t at = r[13];
                for (int i = 0; i < 8; i++) if (h >> i & 1) r[i] = ld(at, 4), at += 4;
                if (h & 0x100) r[15] = ld(at, 4), at += 4, done = true;
                r[13] = at;
            } else if ((h & 0xFF00) == 0xBF00) { if (h & 15) it = h & 31, first = h >> 5 & 7; } // IT; else a hint
            else bad = no;
            break;
        case 24: case 25: { // stm, ldm
            uint32_t at = r[t];
            const uint32_t end = at + 4 * __builtin_popcount(i8);
            const bool load = h & 0x800;
            for (int i = 0; i < 8; i++) if (h >> i & 1) { if (load) r[i] = ld(at, 4); else st(at, r[i], 4); at += 4; }
            if (!load || !(h >> t & 1)) r[t] = end;
            break;
        }
        case 26: case 27:
            if ((h >> 8 & 15) >= 14) bad = no;
            else if (cond(h >> 8 & 15)) next = pc + 4 + (uint32_t)(int8_t)i8 * 2;
            break;
        case 28: next = pc + 4 + (uint32_t)((int32_t)(h << 21) >> 20); break;
        default: bad = no;
        }
        if (bad) { H.stop(c, pc, bad); return; }
        if (done) return;
        pc = next;
    }
}
}
void thumb_setup(const ThumbHost &h) { H = h; }
void thumb_run(arc_ctx *c, uint32_t addr) { Cpu u{c}; u.r = c->r; u.run(addr); }
}
