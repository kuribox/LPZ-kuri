// SPDX-License-Identifier: GPL-3.0-or-later
// Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
/* [unified] Pestana "VI-Patch": edita /data/vi-patch/vipatch.txt (la lista de opciones sale del propio archivo, asi que sigue valiendo
 * si VI-Patch agrega opciones) y recarga el payload de VI-Patch. Sin vipatch.txt (VI-Patch no instalado) la pestana no existe.
 * VI-Patch lee el archivo al ARRANCAR el juego y se queda residente; "recargar" = matar su proceso y volver a mandar su ELF al
 * cargador (127.0.0.1:9021), igual que hace el propio VI-Patch con su radio. El ELF de VI-Patch NO viene con este payload: se busca
 * en las rutas de VP_ELF_PATHS o en "vipatch_elf=<ruta>" de /data/lpz/config.txt. */
#pragma once
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/param.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define VP_CFG "/data/vi-patch/vipatch.txt"
#define VP_MAX 48
#define VP_LOCK_PORT 47991   /* VI-Patch lo tiene ocupado (UDP, loopback) mientras corre */
static char g_vp_name[VP_MAX][40];
static int g_vp_val[VP_MAX], g_vp_n;

static const char *const VP_ELF_PATHS[] = {
  "/data/vi-patch/vi-patch.elf", "/data/vi-patch.elf", "/data/payloads/vi-patch.elf", "/data/etaHEN/payloads/vi-patch.elf",
  "/mnt/usb0/vi-patch.elf", "/mnt/usb0/payloads/vi-patch.elf", "/mnt/usb1/vi-patch.elf", "/mnt/usb1/payloads/vi-patch.elf",
  "/mnt/ext0/vi-patch.elf", "/mnt/ext0/payloads/vi-patch.elf", 0 };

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

/* VI-Patch corre si tiene ocupado su puerto UDP de cierre */
static int vp_running(void) {
  int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0;
  struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(VP_LOCK_PORT); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int busy = bind(s, (struct sockaddr *)&a, sizeof a) != 0;
  close(s); return busy;
}
static pid_t vp_find_pid(void) {   /* VI-Patch se nombra "vi-patch.elf" (proceso o hilo) */
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0}; size_t sz = 0; pid_t found = -1;
  if (sysctl(mib, 4, NULL, &sz, NULL, 0)) return -1;
  sz += 16 * 1024; char *buf = malloc(sz); if (!buf) return -1;
  if (sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return -1; }
  for (char *p = buf; p < buf + sz;) {
    struct kinfo_proc *ki = (struct kinfo_proc *)p; if (ki->ki_structsize <= 0) break; p += ki->ki_structsize;
    if (ki->ki_pid == getpid() || ki->ki_pid <= 1) continue;
    if (!strncasecmp(ki->ki_comm, "vi-patch", 8) || !strncasecmp(ki->ki_tdname, "vi-patch", 8)) { found = ki->ki_pid; break; }
  }
  free(buf); return found;
}
static int vp_find_elf(char *out, size_t n) {
  char l[300]; FILE *c = fopen("/data/lpz/config.txt", "r");
  if (c) { while (fgets(l, sizeof l, c)) if (!strncmp(l, "vipatch_elf=", 12)) { l[strcspn(l, "\r\n")] = 0; if (!access(l + 12, R_OK)) { snprintf(out, n, "%s", l + 12); fclose(c); return 1; } } fclose(c); }
  for (int i = 0; VP_ELF_PATHS[i]; i++) if (!access(VP_ELF_PATHS[i], R_OK)) { snprintf(out, n, "%s", VP_ELF_PATHS[i]); return 1; }
  return 0;
}
static void vp_wait(int want_running, int ms) { for (int t = 0; t < ms; t += 100) { if (vp_running() == want_running) return; usleep(100000); } }

/* "recargar": 1) busca el ELF (si no esta, no se toca nada) 2) mata el VI-Patch que corre 3) manda el ELF al cargador y espera a que arranque.
 * Devuelve 0 si arranco. 'msg' = explicacion corta para el menu. */
static int vp_reload(char *msg, size_t mn) {
  char path[300];
  if (!vp_find_elf(path, sizeof path)) { snprintf(msg, mn, "vi-patch.elf not found: copy it to /data/vi-patch/"); return -1; }
  FILE *f = fopen(path, "rb"); if (!f) { snprintf(msg, mn, "cannot read %s", path); return -1; }
  fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
  if (sz < 64 || sz > (24L << 20)) { fclose(f); snprintf(msg, mn, "%s does not look like an ELF", path); return -1; }
  unsigned char *b = malloc((size_t)sz);
  if (!b || fread(b, 1, (size_t)sz, f) != (size_t)sz || memcmp(b, "\x7f" "ELF", 4)) { fclose(f); free(b); snprintf(msg, mn, "%s is not a valid ELF", path); return -1; }
  fclose(f);
  if (vp_running()) {
    pid_t pid = vp_find_pid();
    if (pid <= 0) { free(b); snprintf(msg, mn, "VI-Patch is running but its process was not found"); return -1; }
    kill(pid, SIGKILL); vp_wait(0, 3000);
    if (vp_running()) { free(b); snprintf(msg, mn, "could not stop VI-Patch"); return -1; }
  }
  int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a; memset(&a, 0, sizeof a);
  a.sin_family = AF_INET; a.sin_port = htons(9021); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof a)) { if (s >= 0) close(s); free(b); snprintf(msg, mn, "VI-Patch stopped; loader (9021) unreachable. Send its ELF"); return -1; }
  size_t off = 0; while (off < (size_t)sz) { ssize_t k = write(s, b + off, (size_t)sz - off); if (k <= 0) break; off += (size_t)k; }
  close(s); free(b);
  if (off != (size_t)sz) { snprintf(msg, mn, "VI-Patch stopped; sending the ELF failed. Send it yourself"); return -1; }
  vp_wait(1, 5000);
  if (!vp_running()) { snprintf(msg, mn, "ELF sent but VI-Patch did not start (see its log)"); return -1; }
  snprintf(msg, mn, "VI-Patch reloaded");
  return 0;
}
