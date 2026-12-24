// leftovers <program> <game file>...: how much of a game file is in a program. Runs of 16 bytes or more that both hold are
// counted; a program that was made without the game shares only names of system calls, digits and error texts (a few KB).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { W = 16, LONGEST = 200, MOST = 65536 };
static uint8_t *file(const char *p, size_t *n) {
    FILE *f = fopen(p, "rb");
    if (!f) { perror(p); exit(2); }
    fseek(f, 0, SEEK_END), *n = (size_t)ftell(f), rewind(f);
    uint8_t *b = calloc(*n + 64, 1);
    if (fread(b, 1, *n, f) != *n) { perror(p); exit(2); }
    return fclose(f), b;
}
static uint64_t key(const uint8_t *p) {
    uint64_t a, b;
    memcpy(&a, p, 8), memcpy(&b, p + 8, 8);
    a = ((a * 0x9E3779B97F4A7C15ull) ^ b) * 0xD6E8FEB86659FD93ull;
    return a ^ a >> 31;
}
static int dull(const uint8_t *p) { // padding and tables of small numbers are in everything
    int seen[256] = {0}, d = 0;
    for (int i = 0; i < W; i++) if (!seen[p[i]]++) d++;
    return d < 7;
}
int main(int argc, char **a) {
    if (argc < 3) return 2;
    size_t n;
    uint8_t *x = file(a[1], &n);
    const size_t mask = (1u << 24) - 1;
    uint32_t *at = calloc(mask + 1, 4);
    for (size_t i = 0; i + W <= n; i++) if (!dull(x + i)) at[key(x + i) & mask] = (uint32_t)i + 1;
    int bad = 0;
    for (int k = 2; k < argc; k++) {
        size_t m, all = 0, most = 0;
        uint8_t *g = file(a[k], &m);
        for (size_t i = 0; i + W <= m;) {
            const uint32_t j = dull(g + i) ? 0 : at[key(g + i) & mask];
            if (!j || memcmp(x + j - 1, g + i, W)) { i++; continue; }
            size_t l = W;
            while (i + l < m && j - 1 + l < n && g[i + l] == x[j - 1 + l]) l++;
            all += l, i += l;
            if (l > most) most = l;
        }
        const char *s = strrchr(a[k], '/');
        printf("  %-14s %zu bytes in common, the longest run %zu\n", s ? s + 1 : a[k], all, most);
        if (all > MOST || most > LONGEST) bad = 1;
        free(g);
    }
    return bad;
}
