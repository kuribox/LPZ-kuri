/* Menoli boot3 - na abertura: 3o buffer de tela (intercepta o registro dos buffers do jogo,
 * acrescentando um nosso no mesmo conjunto) + reduz o heap de render ("transient") do jogo na abertura, para sobrar
 * memoria direta livre (para a frame gen). Nao altera arquivos: so a memoria do processo.
 *
 * Fluxo: rodar com o jogo FECHADO -> espera o jogo abrir (ate 10 min) -> congela o processo
 * (SIGSTOP) -> confere os bytes originais e que o heap ainda nao foi criado -> troca
 * 0x2d80 paginas (728 MB) por HEAP_PAGES -> descongela. Log em /data/lpz/boot3.txt
 * Baseado nos enderecos publicados pelo an FPS unlocker for PS5 (base_highres). */
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <unistd.h>
#include <time.h>
#include <ps5/kernel.h>
#ifdef FOUR_BUF
#include "cave4.h"   /* versao Private: 3o e 4o buffer (quadro extra quando o jogo atrasa) */
#else
#include "cave.h"
#include "../shared/vi_guard.h"   /* [unified] coexistencia con VI-Patch */
#include "../shared/ehcave.h"    /* [unified] el codigo vive en el final del .eh_frame del juego */
static void notify_fail(const char *msg);   /* [unified] 0042 de LPZ v1.3.3: aviso de fallo con motivo; el launcher no repite uno generico */
static uint64_t g_cave_va;         /* VA de la rutina del 3er buffer (se calcula al aplicar) */
#endif
typedef struct { uint32_t app_id; uint64_t u1; uint32_t app_type; char title_id[10]; char u2[0x3c]; } app_info_t;
int sceKernelGetAppInfo(pid_t pid, app_info_t *info);
#include "../shared/notify_cfg.h"
static void notify(const char *msg) {   /* [unified] aviso de depuracion + klog, como VI-Patch (shared/notify_cfg.h) */
  kuri_note(msg);
}
static void notify_fail(const char *msg) { FILE *w = fopen("/data/lpz/boot3_avisou", "w"); if (w) fclose(w); notify(msg); }   /* [unified] marca: el launcher no repite un aviso generico */
#define BASE            0x400000UL
#define HEAP_IMM        (BASE + 0x3e0fb70)   /* b8 50350000 (Pro) bb 802d0000 (base) */
#define HEAP_CREATED    (BASE + 0xe3d1f20)   /* qword: paginas do heap, 0 ate ser criado */
#define HEAP_PAGES_STOCK 0x2d80u             /* 728 MB em paginas de 64 KB */
#ifdef FOUR_BUF
#define POOL_CUT         0xA000000ULL        /* 160 MB: 2 buffers de tela (64) + MihawkGen (94) */
#else
#define POOL_CUT         0x8000000ULL        /* 128 MB tirados do pool principal */
#endif
static const uint8_t STOCK[10] = {0xb8, 0x50, 0x35, 0x00, 0x00, 0xbb, 0x80, 0x2d, 0x00, 0x00};

static FILE *g_log;
static long ms_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000L + t.tv_nsec / 1000000L; }

static pid_t find_game(void) {
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0}; size_t sz = 0; pid_t found = -1;
  if (sysctl(mib, 4, NULL, &sz, NULL, 0)) return -1;
  sz += 16 * 1024;
  void *buf = malloc(sz); if (!buf) return -1;
  if (sysctl(mib, 4, buf, &sz, NULL, 0)) { free(buf); return -1; }
  for (char *p = buf; p < (char *)buf + sz;) { struct kinfo_proc *ki = (struct kinfo_proc *)p; if (ki->ki_structsize <= 0) break; p += ki->ki_structsize;
    if (strcmp(ki->ki_comm, "eboot.bin")) continue;
    if (ki->ki_stat == 5 || (ki->ki_flag & 0x2000)) continue;   /* [unified] zombi (SZOMB) o saliendo (P_WEXIT): el juego que se esta cerrando no cuenta */
    app_info_t ai; memset(&ai, 0, sizeof ai);
    if (!sceKernelGetAppInfo(ki->ki_pid, &ai) && strstr(ai.title_id, "38500")) { found = ki->ki_pid; break; } }
  free(buf); return found;
}
/* [unified] clima (weather fix) y vignette: ya no los aplica Kuri - LPZ, son de VI-Patch */
#include <errno.h>
#ifndef P_WEXIT
#define P_WEXIT 0x02000   /* sys/proc.h: saindo */
#endif
#ifndef SZOMB
#define SZOMB 5           /* sys/proc.h: zumbi */
#endif
static int game_leaving(pid_t pid) {   /* (0007/0008) o jogo esta fechando ou ja fechou: nao tocar nele */
  if (pid <= 0) return 0;
  static union { struct kinfo_proc ki; char raw[4096]; } u; size_t sz = sizeof u;
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, pid};
  if (sysctl(mib, 4, &u, &sz, NULL, 0)) return errno == ESRCH;
  if (sz < __builtin_offsetof(struct kinfo_proc, ki_stat) + 1) return 0;
  return (u.ki.ki_flag & P_WEXIT) || u.ki.ki_stat == SZOMB;
}
static int lpz_copyin(pid_t pid, const void *b, intptr_t a, size_t n) { return game_leaving(pid) ? -1 : kernel_proc_copyin(pid, b, a, n); }
static int lpz_copyout(pid_t pid, intptr_t a, void *b, size_t n) { return game_leaving(pid) ? -1 : kernel_proc_copyout(pid, a, b, n); }
#define kernel_proc_copyin lpz_copyin
#define kernel_proc_copyout lpz_copyout
static int write_code(pid_t pid, intptr_t addr, const void *buf, size_t len) {
  if (!kernel_proc_copyin(pid, buf, addr, len)) return 0;
  intptr_t pg = addr & ~0x3fffL; size_t n = ((addr + len + 0x3fff) & ~0x3fffL) - pg;
  int old = kernel_get_vmem_protection(pid, pg, n);
  if (kernel_mprotect(pid, pg, n, PROT_READ | PROT_WRITE | PROT_EXEC)) return -1;
  int rc = kernel_proc_copyin(pid, buf, addr, len);
  kernel_mprotect(pid, pg, n, old);
  return rc;
}
#include "../shared/unlock.h"   /* [unified] desbloqueo de FPS + 120 Hz (portado de gk-lpz), VI-Patch manda por dominio */
static int g_ul_want, g_ul_fps_ours; static uint64_t g_eh_base;
static void ul_set_flags(pid_t pid, uint32_t bits) {   /* palabra de estado para mihawk: que parte del desbloqueo hice yo */
  uint32_t cur = 0; kernel_proc_copyout(pid, CAVE_STATE + UL_FLAGS_OFF, &cur, 4);
  cur = (cur & 0xffffu) | UL_FLAGS_MAGIC | bits; kernel_proc_copyin(pid, &cur, CAVE_STATE + UL_FLAGS_OFF, 4); }
/* com o processo congelado: 1 = aplicado, 0 = ainda nao carregado (tentar de novo), <0 = desistir */
static int try_patch(pid_t pid) {
  uint8_t cur[10]; uint64_t created = 0;
  if (kernel_proc_copyout(pid, HEAP_IMM, cur, sizeof cur)) return 0;      /* eboot ainda nao mapeado */
  if (cur[0] == 0 && cur[5] == 0) return 0;
  if (memcmp(cur, STOCK, 10)) {
    fprintf(g_log, "bytes do heap diferentes: "); for (int i = 0; i < 10; i++) fprintf(g_log, "%02x", cur[i]);
    fprintf(g_log, "\n"); return -1;
  }
  if (kernel_proc_copyout(pid, HEAP_CREATED, &created, 8)) return 0;
  if (created) { fprintf(g_log, "tarde demais: heap ja criado (%lu paginas)\n", created); return -2; }
  /* memoria para a frame gen: tirada do POOL PRINCIPAL do jogo (streaming, 6236 MB), como o
   * unlocker faz no base_highres; o heap de render fica no tamanho original (resolucao maior). */
  static const uint32_t POOL_RVAS[10] = {0xc7a3e1u, 0xc7a627u, 0x148f3b7u, 0x64a230eu, 0x67a2cf2u,
                                         0x8480de4u, 0x84811d7u, 0x85443a4u, 0x8b032ecu, 0x8b03968u};
  { uint8_t rec[0x80]; int used = 0;   /* (v1.2.1) o registro do 3o buffer tem que estar livre: outro patch do jogo usando a area? nao mexe em nada */
    if (kernel_proc_copyout(pid, CAVE_STATE, rec, sizeof rec)) return 0;
    for (size_t i = 0; i < sizeof rec; i++) used |= rec[i];
    if (used) { fprintf(g_log, "registro do 3o buffer (%#llx) em uso por outro patch: nada aplicado\n", (unsigned long long)CAVE_STATE);
      notify_fail("Kuri - LPZ: frame generation off - another mod uses the memory LPZ needs. The game runs without it"); return -8; } }
  { const char *vc = vi_hard_conflict();   /* [unified] VI-Patch manda: una opcion suya activada pisa nuestro codigo -> no tocamos nada */
    if (vc) { fprintf(g_log, "VI-Patch \"%s\" activado: choca con el codigo de LPZ; nada aplicado (VI-Patch tiene prioridad)\n", vc);
      { char m[200]; snprintf(m, sizeof m, "Kuri - LPZ: frame generation off - turn off the VI-Patch option \"%s\" to use LPZ (VI-Patch has priority)", vc); notify_fail(m); } return -9; }
  }
  { static int eh_fails;   /* (0040 LPZ v1.3.3) el boot3 pilla el juego en el 1er milisegundo: el modulo puede no estar entero en la lista -> reintenta */
    uint64_t ehb = eh_cave_base(pid, eh_fails ? NULL : g_log);   /* [unified] cueva en el .eh_frame: sin competir con las cuevas de .text/bss de VI-Patch */
    if ((!ehb || eh_make_exec(pid, ehb, NULL)) && ++eh_fails < 1500) return 0;
    if (eh_fails) fprintf(g_log, "eh-cave: %d intento(s) hasta que el area estuvo lista\n", eh_fails);
    if (!ehb || eh_make_exec(pid, ehb, g_log)) { fprintf(g_log, "cueva de codigo en .eh_frame no disponible: nada aplicado\n");
      notify_fail("Kuri - LPZ: frame generation couldn't start. Restart the game to try again"); return -9; }
    g_eh_base = ehb; g_cave_va = ehb + EH_CAVE3_OFF; }
  _Static_assert(sizeof CAVE_CODE <= EH_CAVE3_MAX, "rutina del 3er buffer demasiado grande");
  g_ul_want = ul_cfg_unlock(); g_ul_fps_ours = 0;   /* [unified] limite de FPS: lo aplico yo salvo que VI-Patch ("60 FPS"/"40 FPS") lo tenga */
  if (!g_ul_want) fprintf(g_log, "unlock: desactivado (unlock=0): modo LPZ 30 FPS reales / 60 Hz\n");
  else if (ul_vi_owns_fps()) fprintf(g_log, "unlock fps: VI-Patch (60/40 FPS) se encarga del limite de FPS: LPZ cede y adapta el framegen\n");
  else g_ul_fps_ours = ul_preflight(pid, g_log) == 0;
  const uint64_t POOL_STOCK = 0x185c00000ULL, POOL_NEW = POOL_STOCK - POOL_CUT;
  for (int i = 0; i < 10; i++) {
    uint64_t v = 0; kernel_proc_copyout(pid, BASE + POOL_RVAS[i], &v, 8);
    if (v != POOL_STOCK) { fprintf(g_log, "pool: local %d diferente (%#lx)\n", i, v); return -7; }
  }
  int rc = 0;
  for (int i = 0; i < 10 && !rc; i++) {
    rc = write_code(pid, BASE + POOL_RVAS[i], &POOL_NEW, 8);
    uint64_t v = 0; kernel_proc_copyout(pid, BASE + POOL_RVAS[i], &v, 8);
    if (v != POOL_NEW) rc = -1;
  }
  fprintf(g_log, "pool principal: %lu -> %lu MB rc=%d (heap de render original, %u MB)\n",
          POOL_STOCK >> 20, POOL_NEW >> 20, rc, HEAP_PAGES_STOCK / 16);
  if (rc != 0) return -3;
  /* rotina do 3o buffer + troca da chamada do registro */
  uint8_t h[5]; kernel_proc_copyout(pid, CAVE_HOOK, h, 5);
  if (memcmp(h, CAVE_ORIG, 5)) { fprintf(g_log, "chamada do registro diferente: %02x%02x%02x%02x%02x\n", h[0], h[1], h[2], h[3], h[4]); return -5; }
  static const uint8_t zero[0x68];   /* (0037) hasta +0x5f: entrada de la 2a salida guardada por la rutina; (0039) +0x60 tipo de memoria */
  kernel_proc_copyin(pid, zero, CAVE_STATE, sizeof zero);
  uint32_t opts = 1u;   /* bit 0: 3er buffer tambien en HDR. Siempre (0036): hdr_mode=0 de versiones viejas dejaba a LPZ fuera en HDR */
  kernel_proc_copyin(pid, &opts, CAVE_STATE + 0x24, 4);
  fprintf(g_log, "HDR: 3o buffer tambien en HDR (siempre; hdr_mode del config se ignora)\n");
  /* (0038) la rutina primero (comprobada byte a byte, el area sigue ejecutable); el gancho solo si quedo bien. La rutina llama a RegisterBuffers2 y vuelve (ret) */
  int32_t crel = (int32_t)(g_cave_va - (CAVE_HOOK + 5));
  uint8_t call[5] = {0xe8}; memcpy(call + 1, &crel, 4);
  int r1 = eh_write(pid, g_cave_va, CAVE_CODE, sizeof CAVE_CODE);
  int r2 = r1 ? -1 : write_code(pid, CAVE_HOOK, call, 5);
  uint8_t c2[5]; kernel_proc_copyout(pid, CAVE_HOOK, c2, 5);
  int ok = !r1 && !memcmp(c2, call, 5);
  fprintf(g_log, "3o buffer: rutina %#llx rc=%d gancho rc=%d confere=%d\n", (unsigned long long)g_cave_va, r1, r2, ok);
  if (ok && g_ul_fps_ours) { if (ul_apply_cap(pid, g_log)) g_ul_fps_ours = 0; }   /* si falla, sigue el modo 30 FPS de LPZ */
  if (ok) ul_set_flags(pid, g_ul_fps_ours ? UL_F_FPS_OURS : 0);
  return ok ? 1 : -6;
}
/* Correcoes do jogo trazidas do FPS Unlocker (leomars32012-cyber) (PPSA38500 01.002.001), so as correcoes:
 *  close_fix   - CE-108255-1 ao fechar o jogo: pula a checagem sincrona SAVEDATAA00/SPACECHECK00.dat
 * ([unified] weather_fix ya no: el clima es de VI-Patch)
 * Cada trecho so e escrito se estiver com os bytes originais; se ja estiver corrigido (pelo desbloqueador),
 * fica como esta. Grupo com bytes desconhecidos ou misturados: nao mexe. */
struct fix_site { uint32_t rva; uint8_t len; uint8_t orig[20], patch[20]; };
static const struct fix_site CLOSE_FIX[] = {
  {0x65742c0u, 7, {0x48,0x8d,0x9d,0x54,0xfe,0xff,0xff}, {0x31,0xdb,0xe9,0x49,0x04,0x00,0x00}},   /* lea rbx,[rbp-0x1ac] -> xor ebx,ebx; jmp */
};
#ifdef LPZ_SKIP_INTRO
/* (0028, so na build de teste: -DLPZ_SKIP_INTRO) pula o video do logo da Rockstar na abertura. "Skip intro logos" do
 * VI-Patch (ZiZc3, github.com/ZiZc3/VI-Patch), mesmos bytes. Originais conferidos no eboot 01.002.001: 9 bytes livres
 * (int3) e o jmp que a rotina passa a usar; se outro patch ja aplicou, fica como esta. */
static const struct fix_site INTRO_FIX[] = {
  {0x4477f43u, 9, {0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc}, {0xc7,0x47,0x08,0x01,0x00,0x00,0x00,0xeb,0x0f}},
  {0x4477f50u, 16, {0xe9,0x4b,0xe8,0xff,0xff,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc},
                   {0x81,0x7f,0x04,0xa4,0x5f,0x0e,0x05,0x75,0x02,0xeb,0xe8,0xe9,0x40,0xe8,0xff,0xff}},
};
#endif
/* graficos para a frame gen (enderecos do jogo 01.002.001; so aplica se o original bater):
 *   motion blur desligado (o borrao estraga o quadro gerado), sombras e volumetricos mais leves (folga de GPU
 *   para a frame gen manter os 30 FPS do jogo). Achados publicados pelo FPS Unlocker (leomars32012-cyber). */
static const struct fix_site MB_FIX[] = {
  {0x4067792u, 6, {0x8a,0x80,0x28,0x05,0x00,0x00}, {0x30,0xc0,0x90,0x90,0x90,0x90}},   /* motion blur: mov al,[rax+0x528] -> xor al,al */
  {0x64bbf36u, 6, {0x8a,0x80,0x28,0x05,0x00,0x00}, {0x30,0xc0,0x90,0x90,0x90,0x90}},   /* motion blur (2o) */
};
/* modo Performance (padrao; menu: Graphics): sombras e volumetricos mais leves. Native: como o jogo vem */
/* [unified] graficos por separado, como low_shadows=1 / low_reflections=1 / low_volumetric=1 del FPS Unlocker de HSgod
 * (github.com/HSgod/ps5-fpsunlocker-gta6, src/gtavi-unlockfps.c). Ninguno toca sitios de VI-Patch (tools/check_regions.py). */
static const struct fix_site SH_FIX[] = {
  {0x3f74417u, 6, {0x8b,0x83,0x64,0x0c,0x00,0x00}, {0xb8,0x01,0x00,0x00,0x00,0x90}},   /* DirectionalShadowQuality: mapa tier 1 (1280) */
};
static const struct fix_site RF_FIX[] = {
  {0x3f73f11u, 7, {0x83,0xbb,0x88,0x0c,0x00,0x00,0x00}, {0x39,0xc0,0x90,0x90,0x90,0x90,0x90}},   /* ReflectionQuality: cmp [rbx+0xc88],0 -> cmp eax,eax (mapa 256 -> 128) */
};
static const struct fix_site VOL_FIX[] = {
  {0x3f741b9u, 6, {0x8b,0x83,0xa8,0x0d,0x00,0x00}, {0x31,0xc0,0x90,0x90,0x90,0x90}},   /* VolumetricsRaymarchQuality tier 0 */
  {0x3f741c5u, 6, {0x8b,0x83,0xa4,0x0d,0x00,0x00}, {0x31,0xc0,0x90,0x90,0x90,0x90}},   /* VolumetricsLightingQuality tier 0 */
};
static int cfg_key(const char *k, int def) {   /* "k=valor" en /data/lpz/config.txt (def si no esta) */
  int v = def; size_t n = strlen(k); FILE *c = fopen("/data/lpz/config.txt", "r");
  if (c) { char l[128]; while (fgets(l, sizeof l, c)) if (!strncmp(l, k, n) && l[n] == '=') v = atoi(l + n + 1); fclose(c); }
  return v;
}
/* resolucao interna: TAA2U::Update() vira "escala fixa" (18 bytes): mov eax,<escala>; mov [rdi+0x90],eax;
 * mov [rdi+0x94],eax; ret. A frame gen foi feita para 60% (2304x1296 numa saida 4K). */
static struct fix_site g_res_fix = {0x62eadc0u, 18,
  {0xc4,0xe2,0x79,0x18,0x05,0x23,0x0c,0x99,0x03,0xc5,0xf8,0x13,0x87,0x90,0x00,0x00,0x00,0xc3}, {0}};
static int read_res_pct(void) {   /* "res_pct=" no config do LPZ (menu: Render resolution); padrao 60 */
  int v = 60; FILE *c = fopen("/data/lpz/config.txt", "r");
  if (c) { char l[128]; while (fgets(l, sizeof l, c)) if (!strncmp(l, "res_pct=", 8)) v = atoi(l + 8); fclose(c); }
  return v == 0 ? 0 : v >= 50 && v <= 60 ? v : 60;   /* [unified] 0 = Off: el juego usa su resolucion normal */   /* (v1.2.1) acima de 60% o jogo crasha na abertura: valor antigo (65/67%) vira 60 */
}
static int read_native_gfx(void) {   /* (30/11) padrao: graficos como o jogo vem (muita gente ja usa outros patches).
   * "gfx_leve=1" no config do LPZ liga sombras e volumetricos mais leves. (A chave antiga graficos_nativos e ignorada.) */
  int v = 1; FILE *c = fopen("/data/lpz/config.txt", "r");   /* padrao: ligado (folga de GPU para a frame gen); o menu desliga */
  if (c) { char l[128]; while (fgets(l, sizeof l, c)) if (!strncmp(l, "gfx_leve=", 9)) v = atoi(l + 9); fclose(c); }
  return v == 0;
}
static void build_res_fix(int pct) {
  float f = pct / 100.0f; uint32_t b; memcpy(&b, &f, 4);
  static const uint8_t tail[13] = {0x89,0x87,0x90,0x00,0x00,0x00, 0x89,0x87,0x94,0x00,0x00,0x00, 0xc3};
  g_res_fix.patch[0] = 0xb8; memcpy(g_res_fix.patch + 1, &b, 4); memcpy(g_res_fix.patch + 5, tail, 13);
}
static void apply_fix_group(pid_t pid, const struct fix_site *s, int n, const char *name) {
  int orig = 1, done = 1; uint8_t cur[sizeof s->orig];   /* mesmo tamanho dos bytes guardados (antes 10: o de 18 estourava) */
  for (int i = 0; i < n; i++) {
    if (s[i].len > sizeof cur) { fprintf(g_log, "%s: tamanho invalido\n", name); return; }
    if (kernel_proc_copyout(pid, BASE + s[i].rva, cur, s[i].len)) { fprintf(g_log, "%s: leitura falhou\n", name); return; }
    if (memcmp(cur, s[i].orig, s[i].len)) orig = 0;
    if (memcmp(cur, s[i].patch, s[i].len)) done = 0;
  }
  if (done) { fprintf(g_log, "%s: ja estava aplicada\n", name); return; }
  if (!orig) { fprintf(g_log, "%s: bytes diferentes do esperado, nao aplicada\n", name); return; }
  int rc = 0;
  for (int i = 0; i < n && !rc; i++) {
    rc = write_code(pid, BASE + s[i].rva, s[i].patch, s[i].len);
    if (!rc && (kernel_proc_copyout(pid, BASE + s[i].rva, cur, s[i].len) || memcmp(cur, s[i].patch, s[i].len))) rc = -1;
  }
  fprintf(g_log, "%s: aplicada rc=%d\n", name, rc);
}
#include "../shared/payload_off.h"
int main(void) {
  mkdir("/data/lpz", 0777);
  g_log = fopen("/data/lpz/boot3.txt", "w"); if (!g_log) return 1;
  setvbuf(g_log, NULL, _IONBF, 0);
  fprintf(g_log, "lpz framegen boot3: esperando o jogo abrir\n");
  if (find_game() > 0) { fprintf(g_log, "o jogo ja esta aberto: feche e rode de novo\n"); fclose(g_log); notify("Kuri - LPZ: close the game first, then load LPZ"); return 1; }
#ifndef WAIT_FOREVER
  /* (0035) disparado de novo pelo launcher depois de o jogo fechar (ou dos 10 min): espera calado */
  if (access("/data/lpz/boot3_quieto", F_OK)) notify("Kuri - LPZ: ready. Start the game");
  else { remove("/data/lpz/boot3_quieto"); fprintf(g_log, "(de novo, sem notificacao)\n"); }
#endif
  long start = ms_now(); pid_t pid = -1;
#ifdef WAIT_FOREVER
  for (;;) { pid = find_game(); if (pid > 0) break; usleep(2000); }   /* modo automatico: espera o jogo para sempre */
#else
  while (ms_now() - start < 600000) { pid = find_game(); if (pid > 0) break; usleep(1000); }
#endif
  if (pid <= 0) { fprintf(g_log, "o jogo nao abriu em 10 min (o launcher dispara de novo)\n"); fclose(g_log); return 1; }   /* (0003) sem aviso: nao e erro */
  fprintf(g_log, "pid=%d achado em %ld ms\n", pid, ms_now() - start);
  if (cfg_payload_off()) { fprintf(g_log, "interruptor general APAGADO (payload_off=1): no se toca el juego\n"); fclose(g_log); return 0; }   /* [unified] */
  int r = 0, tries = 0;
  for (; tries < 5000; tries++) {                       /* ate ~5 s de tentativas */
    if (game_leaving(pid)) { r = 0; break; }          /* (0008) o jogo fechou no meio */
    int frozen = !kill(pid, SIGSTOP);
    r = try_patch(pid);
    if (frozen) kill(pid, SIGCONT);
    if (r != 0) break;
    usleep(1000);
  }
  fprintf(g_log, "resultado=%d tentativas=%d\n", r, tries);
  if (r != 0 && r != -9 && !game_leaving(pid)) { int frozen = !kill(pid, SIGSTOP);         /* correcoes do jogo (do desbloqueador) */
    apply_fix_group(pid, CLOSE_FIX, 1, "close_fix (fechar o jogo)");
#ifdef LPZ_SKIP_INTRO
    apply_fix_group(pid, INTRO_FIX, 2, "pular a intro (build de teste)");
#endif
    apply_fix_group(pid, MB_FIX, 2, "motion blur");
    fprintf(g_log, "clima y vignette: no los toca Kuri - LPZ (activalos en VI-Patch si los quieres)\n");
    { int old = !read_native_gfx();   /* config viejo: gfx_leve=1 = sombras + volumetricos */
      if (cfg_key("low_shadows", old)) apply_fix_group(pid, SH_FIX, 1, "sombras bajas (HSgod)"); else fprintf(g_log, "sombras: como o jogo vem\n");
      if (cfg_key("low_reflections", 0)) apply_fix_group(pid, RF_FIX, 1, "reflejos bajos (HSgod)"); else fprintf(g_log, "reflejos: como o jogo vem\n");
      if (cfg_key("low_volumetric", old)) apply_fix_group(pid, VOL_FIX, 2, "volumetricos bajos (HSgod)"); else fprintf(g_log, "volumetricos: como o jogo vem\n"); }
    int pct = read_res_pct(); build_res_fix(pct);
    /* (0046 LPZ v1.3.3) con el "1080p" de VI-Patch el juego se quedaba en 1440p y la frame gen se negaba ("texturas fuera de lo previsto"):
     * LPZ aplica su resolucion igualmente; si VI-Patch ya toco el mismo punto, apply_fix_group ve otros bytes y no escribe (queda en el log). */
    if (pct == 0) fprintf(g_log, "resolucao interna: Off (juego normal): LPZ no la toca\n");
    else {
      if (vi_on("1080p")) fprintf(g_log, "resolucao interna: %d%% (VI-Patch con 1080p activado: LPZ tiene prioridad en la resolucion)\n", pct);
      else fprintf(g_log, "resolucao interna: %d%%\n", pct);
      apply_fix_group(pid, &g_res_fix, 1, "resolucao interna (TAA2U)"); }
    if (frozen) kill(pid, SIGCONT); }
  if (r == 1 && g_ul_want && !ul_cfg_hz120()) fprintf(g_log, "120 Hz: desactivado (hz120=0): la pantalla se queda como este; el desbloqueo de FPS sigue" "\n");
  if (r == 1 && g_ul_want && ul_cfg_hz120() && !game_leaving(pid)) {   /* [unified] 120 Hz: lo negocio yo salvo que VI-Patch ("120 Hz") lo tenga */
    int cap60 = g_ul_fps_ours || ul_vi_cap60();
    if (!cap60) fprintf(g_log, "unlock 120 Hz: no hay limite de 60 FPS activo (ni mio ni de VI-Patch): se queda en 60 Hz\n");
    else if (ul_vi_owns_120()) fprintf(g_log, "unlock 120 Hz: VI-Patch (120 Hz) negocia el HDMI; mihawk pone los divisores al medir la pantalla\n");
    else if (ul_f120_negotiate(pid, g_eh_base + EH_F120_OFF, 1, g_log)) ul_set_flags(pid, (g_ul_fps_ours ? UL_F_FPS_OURS : 0) | UL_F_HDMI_OURS);
  }
  fclose(g_log);
  if (r == 1) notify("Kuri - LPZ: game detected. Frame generation turns on by itself after loading - just play");   /* (0042) */
  else if (r != 0 && r != -8 && r != -9) notify_fail("Kuri - LPZ: frame generation couldn't start. Restart the game to try again");   /* -8/-9 ya avisaron; 0 = el juego cerro */
  return r == 1 ? 0 : 1;
}
