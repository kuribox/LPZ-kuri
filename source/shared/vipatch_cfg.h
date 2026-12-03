// SPDX-License-Identifier: GPL-3.0-or-later
// Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
/* [unified] Pestana "VI-Patch": edita /data/vi-patch/vipatch.txt (la lista de opciones sale del propio archivo, asi que sigue valiendo
 * si VI-Patch agrega opciones). Sin vipatch.txt (VI-Patch no instalado) la pestana no existe. VI-Patch lee el archivo al ARRANCAR el
 * juego: los cambios valen en el siguiente arranque. */
#pragma once
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>

#define VP_CFG "/data/vi-patch/vipatch.txt"
#define VP_MAX 48
static char g_vp_name[VP_MAX][40];
static int g_vp_val[VP_MAX], g_vp_n;

static int vp_installed(void) { return access(VP_CFG, F_OK) == 0; }

/* lee "Nombre=0/1" como VI-Patch (ignora # y lineas sin '='; recorta espacios) */
static void vp_load(void) {
  g_vp_n = 0;
  FILE *f = fopen(VP_CFG, "r"); if (!f) return;
  char l[256];
  while (g_vp_n < VP_MAX && fgets(l, sizeof l, f)) {
    char *eq = strchr(l, '='); if (l[0] == '#' || !eq) continue;
    *eq = 0; char *k = l; while (*k == ' ' || *k == '\t') k++;
    char *e = k + strlen(k); while (e > k && (e[-1] == ' ' || e[-1] == '\t')) *--e = 0;
    if (!*k) continue;
    snprintf(g_vp_name[g_vp_n], sizeof g_vp_name[0], "%s", k);
    g_vp_val[g_vp_n] = atoi(eq + 1) != 0; g_vp_n++;
  }
  fclose(f);
}

/* reescribe SOLO la linea de la opcion 'i' (el resto del archivo, comentarios incluidos, queda tal cual) */
static int vp_save(int i) {
  if (i < 0 || i >= g_vp_n) return -1;
  static char in[8192], out[8192 + 64];
  FILE *f = fopen(VP_CFG, "r"); if (!f) return -1;
  size_t n = fread(in, 1, sizeof in - 1, f); int big = !feof(f); fclose(f);
  if (big) return -1;   /* archivo inesperadamente grande: no se toca */
  in[n] = 0;
  size_t o = 0; int done = 0;
  for (char *p = in; *p;) {
    char *nl = strchr(p, '\n'); size_t ll = nl ? (size_t)(nl - p) + 1 : strlen(p);
    char key[64]; size_t kl = 0; const char *eq = memchr(p, '=', ll);
    if (p[0] != '#' && eq) {
      const char *k = p; while (k < eq && (*k == ' ' || *k == '\t')) k++;
      const char *e = eq; while (e > k && (e[-1] == ' ' || e[-1] == '\t')) e--;
      kl = (size_t)(e - k); if (kl < sizeof key) { memcpy(key, k, kl); key[kl] = 0; } else key[0] = 0;
    } else key[0] = 0;
    if (key[0] && !done && !strcasecmp(key, g_vp_name[i])) {
      int w = snprintf(out + o, sizeof out - o, "%s=%d\n", g_vp_name[i], g_vp_val[i]); if (w < 0) return -1; o += (size_t)w; done = 1;
    } else { if (o + ll >= sizeof out) return -1; memcpy(out + o, p, ll); o += ll; }
    p += ll;
  }
  if (!done) { int w = snprintf(out + o, sizeof out - o, "%s%s=%d\n", (o && out[o - 1] != '\n') ? "\n" : "", g_vp_name[i], g_vp_val[i]); if (w < 0) return -1; o += (size_t)w; }
  FILE *w = fopen(VP_CFG ".kuri", "w"); if (!w) return -1;
  size_t k = fwrite(out, 1, o, w); int cl = fclose(w);
  if (k != o || cl) { remove(VP_CFG ".kuri"); return -1; }
  if (rename(VP_CFG ".kuri", VP_CFG)) { remove(VP_CFG ".kuri"); return -1; }
  return 0;
}
