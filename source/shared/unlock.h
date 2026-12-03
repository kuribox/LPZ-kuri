/* [unified] Desbloqueo de FPS + 120 Hz, portado de gk-lpz (que usa los sitios de HSgod/ps5-fpsunlocker-gta6, GPL-3.0) y adaptado:
 *  - VI-Patch manda por DOMINIO (vipatch.txt, ver vi_guard.h): si VI-Patch tiene "60 FPS"/"40 FPS" activo, el limite de FPS es suyo y
 *    aqui NO se escribe; si tiene "120 Hz" activo, la negociacion HDMI es suya y aqui NO se engancha sceVideoOutOpen.
 *  - los 6 divisores de flip-rate son los mismos bytes que escribe VI-Patch (hz_pacing): idempotentes.
 *  - la cueva de negociacion 120 Hz vive en el .eh_frame (shared/ehcave.h), no en las cuevas de .text que usa VI-Patch;
 *    su estado (status) en la cola de la pagina bss 0xDC86000 y los simbolos en 0xA3EDA00 (zona libre de RELRO, como HSgod).
 * El que incluye este archivo tiene que haber definido antes: BASE, write_code(pid, addr, buf, len) e incluido vi_guard.h/ehcave.h.
 */
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

#define UL_CFG_PATH        "/data/lpz/config.txt"
#define UL_TARGET_FPS      60u
#define UL_STATUS_RVA      0xdc86f00u     /* 4 B: 0 pendiente, 1 = 120 Hz activo, 2 = fallback 60 Hz (cola de la pagina del estado de mihawk) */
#define UL_SYM_RVA         0xa3eda00u     /* 24 B de simbolos para la cueva (RELRO libre, como HSgod) */
#define UL_GOT_RVA         0xa3eaa00u     /* sceVideoOutOpen */
#define UL_FRAMELOCK_RVA   0xe7bbb08u     /* u8 frame lock pedido; 0xFF = auto: escribirlo hace que el juego rehaga SetFlipRate */
#define UL_FLAGS_OFF       0x64u          /* palabra en el registro del 3er buffer (CAVE_STATE + 0x64; +0x28..+0x60 son de la rutina del 3er buffer, 0037/0039 de LPZ v1.3.3) */
#define UL_FLAGS_MAGIC     0x12000000u
#define UL_F_FPS_OURS      0x1u           /* el limite de FPS lo aplico yo (boot3) */
#define UL_F_HDMI_OURS     0x2u           /* la negociacion 120 Hz la hice yo (boot3) y los divisores ya estan puestos */

/* ---- configuracion y dominios --------------------------------------------------------------------------------------- */
static inline int ul_cfg_unlock(void) {   /* "unlock=0" en /data/lpz/config.txt devuelve LPZ al modo 30 FPS reales / 60 Hz */
  int v = 1; FILE *c = fopen(UL_CFG_PATH, "r");
  if (c) { char l[128]; while (fgets(l, sizeof l, c)) if (!strncmp(l, "unlock=", 7)) v = atoi(l + 7); fclose(c); }
  return v != 0;
}
static inline int ul_cfg_hz120(void) {   /* "hz120=0": no se pide 120 Hz al HDMI (el desbloqueo de FPS sigue); por defecto 1 */
  int v = 1; FILE *c = fopen(UL_CFG_PATH, "r");
  if (c) { char l[128]; while (fgets(l, sizeof l, c)) if (!strncmp(l, "hz120=", 6)) v = atoi(l + 6); fclose(c); }
  return v != 0;
}
static inline int ul_vi_owns_fps(void) { return vi_on("60 FPS") || vi_on("40 FPS"); }
static inline int ul_vi_owns_120(void) { return vi_on("120 Hz"); }
static inline int ul_vi_cap60(void)    { return vi_on("60 FPS") && !vi_on("40 FPS"); }

/* ---- sitios del juego (01.002.001) ---------------------------------------------------------------------------------- */
struct ul_site { uint32_t rva; uint8_t len, orig[8], patch[8]; uint64_t ctx; };
static struct ul_site g_ul_cap[] = {   /* limite de FPS: se verifican con el hash de 64 B de contexto (rva-32 ..) */
  {0x3f73e51u, 6, {0x8b,0x83,0x1c,0x0e,0x00,0x00}, {0}, 0x3e0bbde362dba7f3ULL},
  {0x40d2be1u, 7, {0x41,0x8b,0x86,0x04,0x02,0x00,0x00}, {0}, 0x612e1eaefff59585ULL},
  {0x3f73ecdu, 6, {0x8b,0x80,0x14,0x06,0x00,0x00}, {0xb8,0xb8,0x0b,0x00,0x00,0x90}, 0x93cde36a8c8b7db0ULL},   /* piso del timer del juego */
  {0x41ec831u, 8, {0xc5,0xfa,0x11,0x05,0x67,0xec,0x9b,0x06}, {0x90,0x90,0x90,0x90,0x90,0x90,0x90,0x90}, 0x5f713fd4d534090cULL}
};
#define UL_NCAP (sizeof g_ul_cap / sizeof g_ul_cap[0])
static const struct ul_site UL_DIV[6] = {   /* divisores de flip-rate: 60/61 -> 120/121 (mismos bytes que VI-Patch hz_pacing) */
  {0x44a326eu, 1, {0x3c}, {0x78}, 0}, {0x44a3288u, 1, {0x3d}, {0x79}, 0},
  {0x851c81eu, 1, {0x3c}, {0x78}, 0}, {0x851c838u, 1, {0x3d}, {0x79}, 0},
  {0x852228cu, 1, {0x3c}, {0x78}, 0}, {0x85222a7u, 1, {0x3d}, {0x79}, 0}
};
static inline void ul_u32le(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static inline uint64_t ul_ctx_hash(const uint8_t *p) { uint64_t h = 0xcbf29ce484222325ULL; for (int i = 0; i < 64; i++) h = (h ^ p[i]) * 0x100000001b3ULL; return h; }

/* 0 = los 4 sitios son los originales del juego 01.002.001 (se puede aplicar); -1 = alguien los cambio / otra version */
static inline int ul_preflight(pid_t pid, FILE *log) {
  ul_u32le(g_ul_cap[0].patch + 1, UL_TARGET_FPS); g_ul_cap[0].patch[0] = 0xb8; g_ul_cap[0].patch[5] = 0x90;
  ul_u32le(g_ul_cap[1].patch + 1, UL_TARGET_FPS); g_ul_cap[1].patch[0] = 0xb8; g_ul_cap[1].patch[5] = 0x66; g_ul_cap[1].patch[6] = 0x90;
  for (size_t i = 0; i < UL_NCAP; i++) {
    uint8_t now[64]; struct ul_site *s = &g_ul_cap[i];
    if (kernel_proc_copyout(pid, BASE + s->rva - 32, now, sizeof now) || ul_ctx_hash(now) != s->ctx || memcmp(now + 32, s->orig, s->len)) {
      fprintf(log, "unlock fps: sitio %zu (%#x) distinto del original; desbloqueo omitido (ningun byte tocado)\n", i, s->rva); return -1; }
  }
  return 0;
}
/* escribe los 4 sitios; si algo falla restaura los ya escritos. 0 = ok */
static inline int ul_apply_cap(pid_t pid, FILE *log) {
  size_t done = 0;
  for (; done < UL_NCAP; done++) {
    struct ul_site *s = &g_ul_cap[done]; uint8_t now[8];
    if (write_code(pid, BASE + s->rva, s->patch, s->len) || kernel_proc_copyout(pid, BASE + s->rva, now, s->len) || memcmp(now, s->patch, s->len)) goto rollback;
  }
  fprintf(log, "unlock fps: limite de %u FPS reales y piso del timer aplicados y verificados\n", UL_TARGET_FPS);
  return 0;
rollback:
  if (done < UL_NCAP) done++;   /* tambien el sitio que fallo: pudo escribirse a medias */
  while (done) { struct ul_site *s = &g_ul_cap[--done]; write_code(pid, BASE + s->rva, s->orig, s->len); }
  fprintf(log, "unlock fps: escritura fallida; restaurado\n");
  return -1;
}
/* divisores: 1 = aplicados ahora, 2 = ya estaban (p. ej. VI-Patch), 0 = no se pudo (bytes mezclados o escritura fallida; restaurado) */
static inline int ul_dividers(pid_t pid, FILE *log) {
  int norig = 0, ndone = 0;
  for (int i = 0; i < 6; i++) { uint8_t b; if (kernel_proc_copyout(pid, BASE + UL_DIV[i].rva, &b, 1)) return 0;
    norig += b == UL_DIV[i].orig[0]; ndone += b == UL_DIV[i].patch[0]; }
  if (ndone == 6) { fprintf(log, "unlock 120 Hz: los 6 divisores de flip-rate ya estaban puestos (VI-Patch u otro)\n"); return 2; }
  if (norig != 6) { fprintf(log, "unlock 120 Hz: divisores en estado mixto (%d orig, %d puestos); no se toca\n", norig, ndone); return 0; }
  int touched = 0;
  for (int i = 0; i < 6; i++) { uint8_t b = 0; touched = i + 1;
    if (write_code(pid, BASE + UL_DIV[i].rva, UL_DIV[i].patch, 1) || kernel_proc_copyout(pid, BASE + UL_DIV[i].rva, &b, 1) || b != UL_DIV[i].patch[0]) goto rollback; }
  { const uint8_t autolock = 0xff; kernel_proc_copyin(pid, &autolock, BASE + UL_FRAMELOCK_RVA, 1); }   /* el juego rehace SetFlipRate con los divisores nuevos */
  fprintf(log, "unlock 120 Hz: 6 divisores de flip-rate aplicados y verificados\n");
  return 1;
rollback:
  while (touched) { touched--; write_code(pid, BASE + UL_DIV[touched].rva, UL_DIV[touched].orig, 1); }
  fprintf(log, "unlock 120 Hz: escritura de divisores fallida; restaurado\n");
  return 0;
}

/* ---- negociacion HDMI 120 Hz (cueva en el .eh_frame) ---------------------------------------------------------------- */
struct ul_syms { uint64_t fn_open, fn_is_supported, fn_configure; };
static const uint8_t ul_f120_template[111] = {   /* wrapper de sceVideoOutOpen de HSgod v1.21: abre, pide el modo 15 (120 Hz) y anota 1 (ok) o 2 (fallback) */
  0x53,0x41,0x54,0x48,0x83,0xec,0x08, 0x4c,0x8d,0x25,0xf2,0x44,0x48,0x01, 0x41,0xff,0x14,0x24, 0x89,0xc3, 0x85,0xdb, 0x78,0x4d, 0x89,0xdf,
  0xbe,0x0f,0x00,0x00,0x00, 0x31,0xd2,0x31,0xc9,0x45,0x31,0xc0, 0x41,0xff,0x54,0x24,0x08, 0x85,0xc0, 0x7e,0x23, 0x89,0xdf,
  0xbe,0x0f,0x00,0x00,0x00, 0x31,0xd2,0x31,0xc9,0x45,0x31,0xc0, 0x41,0xff,0x54,0x24,0x10, 0x85,0xc0, 0x78,0x0c,
  0xc7,0x05,0xb0,0xd0,0xd1,0x04,0x01,0x00,0x00,0x00, 0xeb,0x13, 0x83,0x3d,0xa7,0xd0,0xd1,0x04,0x00, 0x75,0x0a,
  0xc7,0x05,0x9b,0xd0,0xd1,0x04,0x02,0x00,0x00,0x00, 0x89,0xd8, 0x48,0x83,0xc4,0x08, 0x41,0x5c,0x5b,0xc3 };
/* los rel32 hacia los simbolos y el status se recalculan para la direccion real de la cueva (cave_va) */
static inline void ul_f120_build(uint8_t out[sizeof ul_f120_template], uint64_t cave_va) {
  uint32_t cave = (uint32_t)(cave_va - BASE), rel;
  memcpy(out, ul_f120_template, sizeof ul_f120_template);
  rel = UL_SYM_RVA    - (cave + 14u);   memcpy(out + 10,   &rel, 4);
  rel = UL_STATUS_RVA - (cave + 0x50u); memcpy(out + 0x48, &rel, 4);
  rel = UL_STATUS_RVA - (cave + 0x59u); memcpy(out + 0x54, &rel, 4);
  rel = UL_STATUS_RVA - (cave + 0x65u); memcpy(out + 0x5d, &rel, 4);
}
static inline int ul_f120_stage(pid_t pid, const struct ul_syms *syms, uint64_t got, uint64_t cave_va, FILE *log) {
  uint64_t current_got = 0; uint32_t status = 0; uint8_t want[sizeof ul_f120_template], symcur[sizeof *syms];
  if (kernel_proc_copyout(pid, BASE + UL_GOT_RVA, &current_got, 8) || current_got != got || got != syms->fn_open) {
    fprintf(log, "unlock 120 Hz: el slot sceVideoOutOpen cambio antes de instalar; se queda en 60 Hz\n"); return 0; }
  ul_f120_build(want, cave_va);
  if (kernel_proc_copyout(pid, BASE + UL_SYM_RVA, symcur, sizeof symcur) || kernel_proc_copyout(pid, BASE + UL_STATUS_RVA, &status, 4)) {
    fprintf(log, "unlock 120 Hz: no se pudo leer simbolos/status; 60 Hz\n"); return 0; }
  int sz = 1, sc = 1; for (size_t i = 0; i < sizeof symcur; i++) { sz &= symcur[i] == 0; sc &= symcur[i] == 0xcc; }
  if ((!sz && !sc) || status) { fprintf(log, "unlock 120 Hz: simbolos/status ya ocupados por otro; 60 Hz\n"); return 0; }
  uint8_t chk[sizeof want]; struct ul_syms cs;
  if (write_code(pid, BASE + UL_SYM_RVA, syms, sizeof *syms) || eh_write(pid, cave_va, want, sizeof want) ||
      kernel_proc_copyout(pid, cave_va, chk, sizeof chk) || memcmp(chk, want, sizeof want) ||
      kernel_proc_copyout(pid, BASE + UL_SYM_RVA, &cs, sizeof cs) || memcmp(&cs, syms, sizeof cs)) {
    fprintf(log, "unlock 120 Hz: no se pudo preparar la cueva/simbolos; 60 Hz\n"); return 0; }
  if (write_code(pid, BASE + UL_GOT_RVA, &cave_va, 8)) { fprintf(log, "unlock 120 Hz: escritura del GOT fallida; 60 Hz\n"); return 0; }
  uint64_t v = 0;
  if (kernel_proc_copyout(pid, BASE + UL_GOT_RVA, &v, 8) || v != cave_va) { write_code(pid, BASE + UL_GOT_RVA, &got, 8);
    fprintf(log, "unlock 120 Hz: verificacion del GOT fallida; restaurado\n"); return 0; }
  return 1;
}
/* 1 = HDMI 120 Hz confirmado y divisores puestos; 0 = se queda en 60 Hz. El juego corre mientras se espera (solo se congela para el GOT). */
static inline int ul_f120_negotiate(pid_t pid, uint64_t cave_va, int apply_dividers, FILE *log) {
  struct ul_syms syms = {0}; uint32_t vo = 0; uint64_t got = 0, status = 0;
  for (unsigned i = 0; i < 800; i++) {
    if (kill(pid, 0)) return 0;
    if (!kernel_dynlib_handle(pid, "libSceVideoOut.sprx", &vo) && vo) {
      syms.fn_open = (uint64_t)kernel_dynlib_dlsym(pid, vo, "sceVideoOutOpen");
      syms.fn_is_supported = (uint64_t)kernel_dynlib_dlsym(pid, vo, "sceVideoOutIsOutputSupported");
      syms.fn_configure = (uint64_t)kernel_dynlib_dlsym(pid, vo, "sceVideoOutConfigureOutput");
      if (syms.fn_open && syms.fn_is_supported && syms.fn_configure && !kernel_proc_copyout(pid, BASE + UL_GOT_RVA, &got, 8) && got == syms.fn_open) break;
    }
    usleep(5000);
  }
  if (!syms.fn_open || !syms.fn_is_supported || !syms.fn_configure || !got) { fprintf(log, "unlock 120 Hz: simbolos de VideoOut no disponibles tras 4 s; 60 Hz\n"); return 0; }
  if (got != syms.fn_open) { fprintf(log, "unlock 120 Hz: slot %#lx != sceVideoOutOpen %#lx (otra herramienta?); 60 Hz\n", got, syms.fn_open); return 0; }
  if (kill(pid, SIGSTOP)) { fprintf(log, "unlock 120 Hz: no se pudo pausar el juego para instalar; 60 Hz\n"); return 0; }
  usleep(1000);
  int installed = ul_f120_stage(pid, &syms, got, cave_va, log);
  if (kill(pid, SIGCONT)) fprintf(log, "unlock 120 Hz: aviso: SIGCONT fallo tras instalar\n");
  if (!installed) return 0;
  fprintf(log, "unlock 120 Hz: sceVideoOutOpen enganchado; esperando el resultado HDMI\n");
  uint32_t st = 0;
  for (unsigned i = 0; i < 300; i++) {
    if (kill(pid, 0)) return 0;
    if (!kernel_proc_copyout(pid, BASE + UL_STATUS_RVA, &st, 4) && (st == 1 || st == 2)) break;
    usleep(50000);
  }
  (void)status;
  if (st != 1) { fprintf(log, "unlock 120 Hz: HDMI resultado=%u; se queda en 60 Hz\n", st); return 0; }
  fprintf(log, "unlock 120 Hz: HDMI 120 Hz confirmado\n");
  if (apply_dividers && !ul_dividers(pid, log)) return 0;
  return 1;
}

/* ---- ajuste en vivo (mihawk): los globales de tiempo de frame se inicializan despues de que arranca el juego ---------- */
static inline int ul_apply_live(pid_t pid, FILE *f) {
  struct live_site { uint32_t rva; uint8_t len, old[4], patch[4]; } site[] = {
    {0xabab49cu, 4, {0}, {0x3e,0xc3,0xae,0x39}}, {0xabab4a0u, 4, {0}, {0x3e,0xc3,0xae,0x39}},
    {0xe3be220u, 4, {0}, {0}}, {0xe7bbb08u, 1, {0}, {0xff}} };
  uint32_t want = 1000000u / UL_TARGET_FPS, current = 0;
  memcpy(site[2].patch, &want, 4);
  for (int attempt = 0; attempt < 50; attempt++) { if (!kernel_proc_copyout(pid, BASE + site[2].rva, &current, 4) && current) break; usleep(100000); }
  if (current == 0 || current > 500000) { fprintf(f, "unlock live: tiempo de frame objetivo sin inicializar o absurdo (%u us)\n", current); return 0; }
  for (size_t i = 0; i < sizeof site / sizeof site[0]; i++)
    if (kernel_proc_copyout(pid, BASE + site[i].rva, site[i].old, site[i].len)) { fprintf(f, "unlock live: no se pudo leer el sitio %zu\n", i); return 0; }
  size_t written = 0;
  for (; written < sizeof site / sizeof site[0]; written++) {
    uint8_t check[4];
    if (kernel_proc_copyin(pid, site[written].patch, BASE + site[written].rva, site[written].len) ||
        kernel_proc_copyout(pid, BASE + site[written].rva, check, site[written].len) || memcmp(check, site[written].patch, site[written].len)) goto rollback;
  }
  fprintf(f, "unlock live: tope %u FPS, objetivo %u us y pisos del timer verificados\n", UL_TARGET_FPS, want);
  return 1;
rollback:
  written++;
  while (written) { struct live_site *s = &site[--written]; kernel_proc_copyin(pid, s->old, BASE + s->rva, s->len); }
  fprintf(f, "unlock live: escritura/lectura fallida; restaurado\n");
  return 0;
}
