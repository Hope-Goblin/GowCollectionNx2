/* Every GXP of a folder as GLSL for vitart's renderers. Shader translation: soyjxck/vitarecomp (MIT). */
#include "gxp_hlsl.h"
#include "usse.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
char *gxp_text(const gxp_program *, const gxp_hlsl_bind *, int, char *, size_t);
int main(int c, char **v) { int ok = 0, bad = 0; DIR *d = opendir(v[1]); struct dirent *e;
 while ((e = readdir(d))) { size_t n = strlen(e->d_name); if (n < 5 || strcmp(e->d_name + n - 4, ".gxp")) continue; char a[1024]; snprintf(a, sizeof a, "%s/%s", v[1], e->d_name);
  FILE *f = fopen(a, "rb"); fseek(f, 0, 2); long z = ftell(f); rewind(f); uint8_t *b = malloc(z); fread(b, 1, z, f); fclose(f); gxp_program p; int r = gxp_parse(&p, b, z); if (r) { printf("%s parse %d\n", e->d_name, r); bad++; continue; }
  int frag = p.flags & GXP_FLAG_FRAGMENT; snprintf(a, sizeof a, "%s/%.*s.%s", v[2], (int)n - 4, e->d_name, frag ? "frag" : "vert"); f = fopen(a, "rb"); if (f) { fclose(f); ok++; continue; }
  gxp_hlsl_bind k; memset(&k, 0, sizeof k); for (unsigned u = 0; u < GXP_TEXTURE_UNITS; u++) if ((p.textures_used >> u) & 1) { const uint8_t *q = gxp_find_param(&p, GXP_SAMPLER, u); k.tex_components[u] = 4; k.tex_type[u] = USSE_U8; k.tex_cube[u] = q && (q[7] >> 4) != 0; }
  if (frag) k.slots = p.slots_used & ((1u << GXP_SLOT_POSITION) - 1); else for (unsigned s = 0; s < GXP_SLOT_POSITION; s++) if (p.out_count[s]) k.slots |= 1u << s;
  k.pa_words = (p.pa_count + 3u) & ~3u; char w[200]; char *t = gxp_text(&p, &k, 1, w, sizeof w); if (!t) { printf("%s not translated: %s\n", e->d_name, w); bad++; continue; }
  if (p.flags & GXP_FLAG_FRAGCOLOR) printf("%s reads the pixel\n", e->d_name);
  f = fopen(a, "w"); fputs("#version 450\n", f); fputs(t, f); fclose(f); free(t); gxp_free(&p); ok++; }
 printf("%d translated, %d not\n", ok, bad); return 0; }
