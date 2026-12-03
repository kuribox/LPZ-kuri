/* Menoli - menu de configuracao da frame gen (logica no injetor; desenho no menu.comp).
 * O injetor le o controle (gancho no scePadReadState do jogo), cuida das combinacoes de 3 botoes,
 * monta o texto do menu em mh_state.ui e grava as escolhas em /data/lpz/config.txt.
 * Incluido em main.c (usa kernel_proc_copyin/out, MH_STATE_ADDR e a struct mh_state). */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

/* botoes do scePadReadState */
#define BT_UP 0x10u
#define BT_RIGHT 0x20u
#define BT_DOWN 0x40u
#define BT_LEFT 0x80u
#define BT_L1 0x400u
#define BT_R1 0x800u
#define BT_TRI 0x1000u
#define BT_CIRCLE 0x2000u
#define BT_CROSS 0x4000u
#define BT_SQUARE 0x8000u
#define BT_OPTIONS 0x8u
#define BT_L3 0x2u
#define BT_R3 0x4u
#define BT_TOUCH 0x100000u

struct combo { uint32_t mask; const char *name; };
static const struct combo COMBOS[] = {
  {BT_L1 | BT_R1 | BT_RIGHT, "L1+R1+Right"},
  {BT_L1 | BT_R1 | BT_LEFT, "L1+R1+Left"},
  {BT_L1 | BT_R1 | BT_UP, "L1+R1+Up"},
  {BT_L1 | BT_R1 | BT_DOWN, "L1+R1+Down"},
  {BT_L1 | BT_R1 | BT_SQUARE, "L1+R1+Square"},
  {BT_L1 | BT_R1 | BT_TOUCH, "L1+R1+Touchpad"},
  {BT_L1 | BT_R1 | BT_OPTIONS, "L1+R1+Options"},
  {BT_L3 | BT_R3 | BT_RIGHT, "L3+R3+Right"},   /* (v1.2.1) sem L1+R1: nao briga com atalhos de cheats que usam L1+R1 */
  {BT_L3 | BT_R3 | BT_LEFT, "L3+R3+Left"},
};
#define NCOMBOS ((int)(sizeof COMBOS / sizeof COMBOS[0]))

static const char *SHARP_NAME[] = {"Off", "1 (soft)", "2", "3", "4 (default)", "5", "6 (strong)"};
static const float SHARP_VAL[] = {-1.0f, 2.0f, 1.5f, 1.1f, 0.7f, 0.45f, 0.2f};   /* RCAS: escala = 2^-valor */
#define NSHARP 7
/* [unified] 50 / 55 / 60 % y Off (0 = juego normal: LPZ no toca la resolucion). 65/67 % se quitaron: crashean el juego al abrir. */
static const int RES_VAL[] = {50, 55, 60, 0};
#define NRES 4
static int res_off(int idx) { return RES_VAL[idx] == 0; }
static void res_label(int idx, char *b, size_t n) { if (RES_VAL[idx]) snprintf(b, n, "%d%%", RES_VAL[idx]); else snprintf(b, n, "Off (normal)"); }

struct settings {
  int fg, modo, res, sharp, fila, fps, c_menu, c_fg, fluxo, preset, gfx, fx, blur;   /* fx: chaves do Guard (1 legenda, 2 borda, 4 textos, 16 zona do carro sem conferencia, 32 sem conferencia geral) */   /* res, sharp, c_menu, c_fg, fluxo: indices; gfx: 0 Performance, 1 Native */
};
static struct settings g_set = {1, 7, 2, 4, 2, 0, 0, 1, 0, 1, 0, 49, 0};   /* (30/11) padrao: MihawkGen, preset Performance (gerador + personagem + legenda), fila 2, sem FPS na tela */
static const int FLUXO_PCT[] = {50, 65, 75};
static const char *const MODO_CFG[] = {"mihawk", "lossless", "qualidade", "vetores", "captura", "hibrido", "guard", "mihawkguard"};
static const char *const MODO_NAME[] = {"MihawkGen (no Guard)", "Lossless", "Lossless Quality", "Game vectors", "Capture (test)", "Lossless + vectors", "Lossless", "MihawkGen"};
/* ordem no menu (Qualidade e Captura so pelo config) */
static const int MODO_CICLO[] = {6, 7, 1, 0};
#define NCICLO 4
#define NMODO 4   /* o 5o (captura) so pelo config */
#define NFLUXO 3
/* PRESETS: o que a maioria precisa escolher. Mudar algo nas avancadas vira "Personalizado". */
struct preset { const char *name, *d1, *d2; int fx, blur, unlock, hz, filt; };   /* filt: 1 = filtro encendido con nitidez 8 y el color de PRESET_COLOR */   /* [unified] unlock/hz: desbloqueo de FPS y salida a 120 Hz */
/* O preset so escolhe as correcoes de imagem (chaves do Guard, fx) e o motion blur; o gerador e escolhido a parte. */
static const struct preset PRESETS[] = {
  {"60 Hz + Filter",  "Game at 30 + frame gen = 60. No unlock.",  "Sharpen 8 + color look. For 60 Hz TVs.",   49, 0, 0, 0, 1},   /* [unified] a 60 Hz el unlock no da reales extra con frame gen */
  {"60 Hz",           "Game at 30 + frame gen = 60. No unlock.",  "No image filter. For 60 Hz TVs.",          49, 0, 0, 0, 0},
  {"120 Hz + Filter", "Unlocked FPS, one generated per real.",    "Sharpen 8 + color look. Needs 120 Hz TV.",  49, 0, 1, 1, 1},
  {"120 Hz",          "Unlocked FPS, one generated per real.",    "No image filter. Needs a 120 Hz TV.",      49, 0, 1, 1, 0},
  {"Custom",          "Your own mix, set in More settings:",      "fixes, blur, FPS unlock, 120 Hz, filter.", -1, 0, -1, -1, -1},
};
#define NPRESET 5
#define PRESET_CUSTOM 4
#define PRESET_PADRAO 0   /* 60 Hz */
static int g_unlock, g_hz120;   /* [unified] definidos mas abajo (los presets los cambian) */
#ifdef NO_LSFG
static int g_has_lsfg = 0;   /* versao de distribuicao: Lossless so com o pacote do jogador (/data/lpz/lossless.pack) */
#else
static int g_has_lsfg = 1;   /* Lossless disponivel (shaders do Lossless.dll do jogador) */
#endif
static void preset_apply(int i);   /* [unified] definidos despues del filtro (g_fx) */
static int preset_guess(void);
/* O Lossless pode ser escolhido? Hoje: a build traz os shaders do Lossless. (E aqui que entra a conferencia do
 * Lossless.dll do proprio jogador quando o carregamento pelo DLL existir.) */
static char g_pack_msg[96] = "built in";   /* resultado da carga do pacote (vai para o log) */
static int lossless_ready(void) { return g_has_lsfg; }
static int g_gclean = 1;   /* [unified] guard_clean=0: sin limpieza de puntos tras el Guard (se conserva al guardar) */
static int g_guard = 1;   /* [unified] guard=0: palabra 12 del menu con el bit 31 (el Guard y el motion blur salen sin hacer nada: queda el generador puro). Vale al instante y con MihawkGen y Lossless */
static int g_lsh = 1, g_lrf = 0, g_lvol = 1, g_lsh_boot = 1, g_lrf_boot = 0, g_lvol_boot = 1, g_have_lg;   /* [unified] sombras / reflejos / volumetricos bajos (HSgod) */
static int g_res_boot = 2, g_gfx_boot;                             /* resolucao com que o jogo abriu */
static int g_vg_stage = 2;   /* vetores do jogo: 1 = so medir/projetar/preencher (gerado = copia do atual), 2 = completo */
static int g_vg_hold = 0;    /* vetores do jogo: frame gen segurada ate achar as texturas definitivas */
static int g_ib = 0;  /* desligado: no PS5 o INDIRECT_BUFFER vindo da lista do jogo travou a abertura */                                   /* lista por INDIRECT_BUFFER (lista_ib=0 desliga) */
static int g_hdr_opt = 1, g_hdr_boot = 1;   /* "hdr=1": frame gen tambem com o jogo em HDR (experimental; o boot3 le ao abrir o jogo) */
static int g_vig_boot = 1;   /* o que valia quando o jogo abriu (o boot3 aplica na abertura) */
static int g_weather_raw = 2;   /* [unified] weather_fix: 0 off, 1 siempre, 2 auto (cede si VI-Patch tiene el suyo); el menu no lo degrada a 1 al guardar */
/* [unified] filtro de imagen (nitidez + color), independiente del generador. Pasos -10..10 en los deslizadores. */
static struct { int on, mode, sharp, bri, con, sat, vib, tmp, gam, blk, wht, r, g, b, col; } g_fx = {0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};   /* col: 1 = los ajustes de color se aplican, 0 = se ignoran (para comparar) */
#define NFXS 9
static const char *const FXS_NAME[NFXS] = {"Off", "1 (soft)", "2", "3", "4 (default)", "5", "6", "7", "8 (strong)"};
static const float FXS_AMT[NFXS] = {0.0f, 0.35f, 0.6f, 0.9f, 1.2f, 1.6f, 2.1f, 2.7f, 3.5f};          /* Standard: unsharp de radio ~2 px: sale = e + k * (e - desenfoque) */
static const float FXR_STOPS[NFXS] = {0.0f, 1.6f, 1.3f, 1.0f, 0.7f, 0.45f, 0.25f, 0.1f, 0.0f};      /* FSR: RCAS de FidelityFX, escala = 2^-stops */
static const char *const FXM_NAME[2] = {"Standard", "FSR (RCAS)"};
static int g_fb_fx, g_fx_mount_want;   /* g_fx_mount_want: lo que esta montado en el pipe (lo fija el injector) */
static int fx_want_mode(void) { return (!g_fb_fx && (g_fx.on || g_fx.col)) ? 2 : 0; }   /* 0 no, 2 = nitidez (2 fases) + color; la nitidez 0 = sale al instante: encender/apagar el filtro es lo unico que remonta */
static uint32_t fx_pk(int a, int b, int c, int d) { return (uint32_t)(uint8_t)a | ((uint32_t)(uint8_t)b << 8) | ((uint32_t)(uint8_t)c << 16) | ((uint32_t)(uint8_t)d << 24); }
/* las 6 palabras 4..9 del buffer UI que lee fx.comp: 4 = "FXON" (sin ella el kernel no hace nada), 5..7 = pasos -10..10 empaquetados (int8),
 * 8 = fuerza de la nitidez (float; 0 = sin nitidez), 9 = modo (0 Standard, 1 FSR RCAS) */
static void fx_words(uint32_t *w) {
  float amt = (g_fx.sharp > 0 && g_fx.sharp < NFXS) ? (g_fx.mode ? exp2f(-FXR_STOPS[g_fx.sharp]) : FXS_AMT[g_fx.sharp]) : 0.0f;
  if (!g_fx.on) amt = 0.0f;   /* nitidez apagada: solo queda el color (si esta encendido) */
  w[0] = (!g_fb_fx && (g_fx.on || g_fx.col)) ? 0x46584F4Eu : 0u;
  if (g_fx.col) { w[1] = fx_pk(g_fx.bri, g_fx.con, g_fx.sat, g_fx.vib); w[2] = fx_pk(g_fx.tmp, g_fx.gam, g_fx.blk, g_fx.wht); w[3] = fx_pk(g_fx.r, g_fx.g, g_fx.b, 0); }
  else w[1] = w[2] = w[3] = 0;   /* color neutro */
  memcpy(&w[4], &amt, 4); w[5] = (uint32_t)(g_fx.mode ? 1 : 0);
}
static void fx_reset_colors(void) { g_fx.bri = g_fx.con = g_fx.sat = g_fx.vib = g_fx.tmp = g_fx.gam = g_fx.blk = g_fx.wht = g_fx.r = g_fx.g = g_fx.b = 0; }
static void fx_reset_all(void) { fx_reset_colors(); g_fx.mode = 0; g_fx.sharp = 4; }   /* el interruptor On/Off no cambia */
/* texto de un paso en un buffer ESTATICO por fila (las filas guardan el puntero: nada de variables locales) */
static const char *fx_txt(int slot, int v) { static char b[16][16]; if (v) snprintf(b[slot & 15], 16, "%+d", v); else snprintf(b[slot & 15], 16, "0"); return b[slot & 15]; }
static int g_hz120 = 1, g_hz120_boot = 1;   /* [unified] salida HDMI a 120 Hz, aparte del desbloqueo de FPS (solo al abrir el juego) */
static int g_fb_fx, g_fb_modo;   /* [unified] suspendidos tras un fallo (solo en ejecucion; el archivo de configuracion conserva lo que eligio el usuario) */
#define SUSP_PATH "/data/lpz/suspended.txt"
static void susp_save(void) { if (!g_fb_fx && !g_fb_modo) { remove(SUSP_PATH); return; } FILE *c = fopen(SUSP_PATH, "w"); if (c) { fprintf(c, "fx=%d\nmodo=%d\n", g_fb_fx, g_fb_modo); fclose(c); } }
static const char *fb_msg(void) { static char m[140]; if (!g_fb_fx && !g_fb_modo) return "";
  snprintf(m, sizeof m, "Suspended after a problem: %s%s%s. Your settings were kept. Press Reload to try again.", g_fb_modo ? "Lossless" : "", g_fb_modo && g_fb_fx ? " and " : "", g_fb_fx ? "image filter" : ""); return m; }
static const char *fb_short(void) { static char m[64]; snprintf(m, sizeof m, "Suspended: %s%s%s. Use Reload.", g_fb_modo ? "Lossless" : "", g_fb_modo && g_fb_fx ? " + " : "", g_fb_fx ? "image filter" : ""); return m; }
/* [unified] color de los presets "+ Filter": brillo, contraste, saturacion, vibrance, temperatura, gamma, negros, blancos, R, G, B */
static const signed char PRESET_COLOR[11] = {0, 1, 1, 1, -2, -1, -2, 1, -1, 0, 1};
static int *fx_col_ptr(int i) { int *p[11] = {&g_fx.bri, &g_fx.con, &g_fx.sat, &g_fx.vib, &g_fx.tmp, &g_fx.gam, &g_fx.blk, &g_fx.wht, &g_fx.r, &g_fx.g, &g_fx.b}; return p[i]; }
static void preset_apply(int i) {
  if (i != PRESET_CUSTOM) { const struct preset *p = &PRESETS[i];
    g_set.fx = p->fx; g_set.blur = p->blur; g_unlock = p->unlock; g_hz120 = p->hz;
    if (p->filt) { g_fb_fx = 0; susp_save(); g_fx.on = 1; g_fx.sharp = NFXS - 1; g_fx.col = 1; for (int k = 0; k < 11; k++) *fx_col_ptr(k) = PRESET_COLOR[k]; }
    else { g_fb_fx = 0; susp_save(); g_fx.on = 0; g_fx.col = 0; } }
  g_set.preset = i;
}
static int preset_guess(void) {   /* el preset sale de lo que esta puesto */
  int fon = g_fx.on || g_fb_fx, fok = fon && g_fx.sharp == NFXS - 1 && g_fx.col;
  for (int k = 0; fok && k < 11; k++) if (*fx_col_ptr(k) != PRESET_COLOR[k]) fok = 0;
  for (int i = 0; i < PRESET_CUSTOM; i++) { const struct preset *p = &PRESETS[i];
    if (p->fx == g_set.fx && p->blur == g_set.blur && p->unlock == g_unlock && p->hz == g_hz120 && (p->filt ? fok : (!fon && !g_fx.col))) return i; }
  return PRESET_CUSTOM;
}
#include "../shared/vipatch_cfg.h"   /* [unified] pestana VI-Patch */
static int g_payload_off = 0;   /* [unified] interruptor general (solo en la pagina web): 1 = el payload no hace nada */
static int g_web_view = 0;       /* 1 mientras la pagina web arma sus filas (hay filas que el panel del juego no muestra) */
static int g_unlock = 1, g_unlock_boot = 1;   /* [unified] unlock=1: 60 FPS reales + framegen a 120 Hz (portado de gk-lpz); VI-Patch manda por dominio */
static int g_hdr_guard = 1, g_no_vig = 1, g_weather = 1, g_weather_boot = 1, g_network = 1;   /* (0012) g_network: 0 = sem pagina e sem report */   /* (0004) g_weather: correcao de clima embutida */
static int g_hdr_guard_dummy_0004;   /* em HDR fica o gerador puro (30/11: a textura de vetores do jogo chega com LIXO em HDR; "hdr_guard=1" so para teste); "no_vignette=0": vignette do jogo (o boot3 le) */
static int g_hdr_now = 0;                   /* o jogo esta em HDR nesta sessao (o injetor preenche) */
static int g_modo_saved = 0, g_fluxo_saved = 0;        /* modo/fluxo gravados: so depois de 10 s rodando sem problema */

#define CFG_PATH "/data/lpz/config.txt"

static int cfg_int(const char *l, const char *key, int *out) {
  size_t n = strlen(key);
  if (strncmp(l, key, n) || l[n] != '=') return 0;
  *out = atoi(l + n + 1); return 1;
}
static void settings_load(void) {
  FILE *c = fopen(CFG_PATH, "r"); int have_preset = 0, have_blur = 0;
  if (c) {
    char l[128]; int v;
    while (fgets(l, sizeof l, c)) {
      if (cfg_int(l, "frame_gen", &v)) g_set.fg = v != 0;
      if (!strncmp(l, "modo=", 5)) g_set.modo = !strncmp(l + 5, "mihawkguard", 11) ? 7 : !strncmp(l + 5, "guard", 5) ? 6 : !strncmp(l + 5, "hibrido", 7) ? 5 : !strncmp(l + 5, "captura", 7) ? 4 : !strncmp(l + 5, "vetores", 7) ? 3 : !strncmp(l + 5, "qualidade", 9) ? 2 : !strncmp(l + 5, "lossless", 8) ? 1 : 0;
      if (cfg_int(l, "fluxo", &v) && v >= 0 && v < NFLUXO) g_set.fluxo = v;
      if (cfg_int(l, "res_pct", &v)) { if (v > 60) v = 60;   /* (v1.2.1) 65/67% da v1.1 crashavam o jogo */ int best = 0; for (int i = 0; i < NRES; i++) if (abs(RES_VAL[i] - v) < abs(RES_VAL[best] - v)) best = i; g_set.res = best; }
      if (cfg_int(l, "lista_ib", &v)) g_ib = v != 0;
      if (cfg_int(l, "hdr_mode", &v)) g_hdr_opt = v != 0;   /* (a chave antiga "hdr" e ignorada) */
      if (cfg_int(l, "hdr_guard", &v)) g_hdr_guard = v != 0;
      if (cfg_int(l, "no_vignette", &v)) g_no_vig = v != 0;
      if (cfg_int(l, "network", &v)) g_network = v != 0;   /* (0012, ideia da danidomi) */
      if (cfg_int(l, "weather_fix", &v)) { g_weather = v != 0; g_weather_raw = v < 0 || v > 2 ? 2 : v; }
      if (cfg_int(l, "payload_off", &v)) g_payload_off = v != 0;   /* [unified] */
      if (cfg_int(l, "filtro", &v)) g_fx.on = v != 0;   /* [unified] filtro de imagen */
      if (cfg_int(l, "filtro_color", &v)) g_fx.col = v != 0;
      if (cfg_int(l, "filtro_nitidez", &v)) g_fx.sharp = v < 0 ? 0 : v >= NFXS ? NFXS - 1 : v;
      if (cfg_int(l, "filtro_brillo", &v)) g_fx.bri = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_contraste", &v)) g_fx.con = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_saturacion", &v)) g_fx.sat = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_vibrance", &v)) g_fx.vib = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_temperatura", &v)) g_fx.tmp = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_gamma", &v)) g_fx.gam = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_modo", &v)) g_fx.mode = v != 0;
      if (cfg_int(l, "filtro_negros", &v)) g_fx.blk = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_blancos", &v)) g_fx.wht = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_rojo", &v)) g_fx.r = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_verde", &v)) g_fx.g = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "filtro_azul", &v)) g_fx.b = v < -10 ? -10 : v > 10 ? 10 : v;
      if (cfg_int(l, "hz120", &v)) g_hz120 = v != 0;   /* [unified] */
      if (cfg_int(l, "unlock", &v)) g_unlock = v != 0;   /* (0004, danidomi) 0 = correcao de clima embutida desligada */
      if (cfg_int(l, "guard", &v)) g_guard = v != 0;
      if (cfg_int(l, "guard_clean", &v)) g_gclean = v != 0;
      if (cfg_int(l, "low_shadows", &v)) { g_lsh = v != 0; g_have_lg = 1; }
      if (cfg_int(l, "low_reflections", &v)) g_lrf = v != 0;
      if (cfg_int(l, "low_volumetric", &v)) g_lvol = v != 0;
      if (cfg_int(l, "gfx_leve", &v)) g_set.gfx = v == 0;   /* gfx: 1 = como o jogo vem (padrao), 0 = sombras/volumetricos leves */
      if (cfg_int(l, "vg_etapa", &v)) g_vg_stage = v;
      if (cfg_int(l, "nitidez", &v) && v >= 0 && v < NSHARP) g_set.sharp = v;
      if (cfg_int(l, "fila_max", &v)) g_set.fila = v >= 3 ? 3 : v > 0 ? 2 : 0;
      if (cfg_int(l, "fps_na_tela", &v)) g_set.fps = v != 0;
      if (cfg_int(l, "atalho_menu", &v) && v >= 0 && v < NCOMBOS) g_set.c_menu = v;
      if (cfg_int(l, "atalho_fg", &v) && v >= 0 && v < NCOMBOS) g_set.c_fg = v;
      if (cfg_int(l, "guard_fx", &v) && v >= 0 && v < 64) g_set.fx = v;
      if (cfg_int(l, "motion_blur", &v) && v >= 0 && v < 4) { g_set.blur = v; have_blur = 1; }
      if (cfg_int(l, "preset_v3", &v) && v >= 0 && v < NPRESET) { g_set.preset = v; have_preset = 1; }   /* (a chave antiga "preset" tinha outra numeracao: ignorada) */
    }
    fclose(c);
  }
  if (g_set.modo == 0) g_set.modo = 7;   /* (v1.2.1) "MihawkGen sem Guard" nao e mais oferecido: quem ficou preso nele (protecao da v1.2) volta ao padrao */
  if (!g_has_lsfg && g_set.modo != 0 && g_set.modo != 7) g_set.modo = 7;   /* sem Lossless: MihawkGen + Guard */
#ifdef NO_LSFG
  if (g_set.modo != 0 && g_set.modo != 7 && !(g_set.modo == 6 && g_has_lsfg)) g_set.modo = 7;
#endif
  (void)have_preset; (void)have_blur; g_set.preset = preset_guess();   /* [unified] el preset sale de lo que esta puesto (60 Hz / 120 Hz / Custom) */
  if (!g_have_lg) g_lsh = g_lvol = !g_set.gfx;   /* config viejo: "Lighter graphics" = sombras + volumetricos */
  g_lsh_boot = g_lsh; g_lrf_boot = g_lrf; g_lvol_boot = g_lvol;
  g_hz120_boot = g_hz120; g_unlock_boot = g_unlock; g_weather_boot = g_weather; g_vig_boot = g_no_vig; g_hdr_boot = g_hdr_opt; g_res_boot = g_set.res; g_gfx_boot = g_set.gfx; g_modo_saved = g_set.modo; g_fluxo_saved = g_set.fluxo;
  { FILE *sf = fopen(SUSP_PATH, "r"); if (sf) { char l[64]; int fx = 0, md = 0; while (fgets(l, sizeof l, sf)) { if (!strncmp(l, "fx=", 3)) fx = atoi(l + 3); if (!strncmp(l, "modo=", 5)) md = atoi(l + 5); } fclose(sf);
    if (fx && (g_fx.on || g_fx.col)) { g_fx.on = 0; g_fb_fx = 1; }                                           /* el archivo sigue diciendo "filtro=1": solo esta sesion arranca sin el */
    if (md && g_set.modo == 6) { g_set.modo = 7; g_set.fluxo = 0; g_fb_modo = 1; }               /* idem Lossless; g_modo_saved conserva 6 */
    susp_save(); } }
  if (g_set.c_fg == g_set.c_menu) g_set.c_fg = (g_set.c_menu + 1) % NCOMBOS;
}
static void settings_save(void) {
  FILE *c = fopen(CFG_PATH, "w");
  if (c) {
    fprintf(c, "frame_gen=%d\npreset_v3=%d\nguard_fx=%d\nmotion_blur=%d\nmodo=%s\nres_pct=%d\ngfx_leve=%d\nnitidez=%d\nfila_max=%d\nfps_na_tela=%d\natalho_menu=%d\natalho_fg=%d\nfluxo=%d\nlista_ib=%d\nvg_etapa=%d\nhdr_mode=%d\nhdr_guard=%d\nnetwork=%d\nunlock=%d\npayload_off=%d\n",
            g_set.fg, g_set.preset, g_set.fx, g_set.blur, MODO_CFG[g_modo_saved], RES_VAL[g_set.res], g_lsh && g_lvol, g_set.sharp, g_set.fila, g_set.fps, g_set.c_menu, g_set.c_fg, g_fluxo_saved, g_ib, g_vg_stage, g_hdr_opt, g_hdr_guard, g_network, g_unlock, g_payload_off);
    fprintf(c, "filtro=%d\nfiltro_nitidez=%d\nfiltro_brillo=%d\nfiltro_contraste=%d\nfiltro_saturacion=%d\nfiltro_vibrance=%d\nfiltro_temperatura=%d\nfiltro_gamma=%d\nfiltro_modo=%d\nfiltro_negros=%d\nfiltro_blancos=%d\nfiltro_rojo=%d\nfiltro_verde=%d\nfiltro_azul=%d\nfiltro_color=%d\nhz120=%d\nlow_shadows=%d\nlow_reflections=%d\nlow_volumetric=%d\nguard=%d\nguard_clean=%d\n",
            (g_fx.on || g_fb_fx), g_fx.sharp, g_fx.bri, g_fx.con, g_fx.sat, g_fx.vib, g_fx.tmp, g_fx.gam, g_fx.mode, g_fx.blk, g_fx.wht, g_fx.r, g_fx.g, g_fx.b, g_fx.col, g_hz120, g_lsh, g_lrf, g_lvol, g_guard, g_gclean);
    fclose(c);
  }
}

/* ---- texto do menu (UTF-8 no codigo, Latin-1 na tela) */
static uint8_t g_ui[MH_UI_BYTES];
static void ui_line(int row, int style, const char *utf8) {
  uint8_t *t = g_ui + 64 + row * MH_UI_COLS; int c = 0;
  memset(t, ' ', MH_UI_COLS);
  for (const uint8_t *s = (const uint8_t *)utf8; *s && c < MH_UI_COLS; s++) {
    uint32_t ch = *s;
    if ((ch & 0xe0) == 0xc0 && s[1]) { ch = ((ch & 0x1f) << 6) | (s[1] & 0x3f); s++; }
    else if (ch >= 0x80) continue;
    t[c++] = ch < 256 ? (uint8_t)ch : '?';
  }
  g_ui[64 + MH_UI_ROWS * MH_UI_COLS + row] = (uint8_t)style;
}
/* item: rotulo a esquerda, valor a direita; o selecionado ganha setas < valor > */
static void ui_item(int row, int sel, const char *label, const char *value) {
  char l[128]; int n = snprintf(l, sizeof l, "   %s", label);
  int vis = 0; for (const char *p = l; *p; p++) if ((*p & 0xc0) != 0x80) vis++;
  int vv = 0; for (const char *p = value; *p; p++) if ((*p & 0xc0) != 0x80) vv++;
  int col = MH_UI_COLS - 3 - vv - (sel ? 4 : 2);
  while (vis < col && n < (int)sizeof l - 1) { l[n++] = ' '; vis++; }
  snprintf(l + n, sizeof l - n, sel ? "< %s >" : "  %s", value);
  ui_line(row, sel ? 2 : 0, l);
}
static void ui_action(int row, int sel, const char *label) {
  char l[96]; snprintf(l, sizeof l, "   %s", label); ui_line(row, sel ? 2 : 0, l);
}

/* duas paginas: 0 = principal, 1 = mais ajustes. Cada item tem 2 linhas de explicacao no rodape (linhas 12 e 13). */
enum { AF_ON, AF_MODE, AF_SHARP, AF_COLORS, AF_RESET, AF_BACK, NFX };   /* [unified] pagina 2: filtro de imagen */
enum { AC_COL, AC_BRI, AC_CON, AC_SAT, AC_VIB, AC_TMP, AC_GAM, AC_BLK, AC_WHT, AC_R, AC_G, AC_B, AC_RESET, AC_BACK, NFC };   /* pagina 3: color */
enum { IT_FG, IT_GEN, IT_GUARD, IT_PRESET, IT_ADV, IT_POWER, IT_RELOAD, IT_CLOSE, NMAIN };   /* (0025) Report e (0026) Motion blur foram para More settings */
/* (0026) More settings: primeiro o que o Custom usa, depois o resto */
enum { AV_FILTER, AV_FIX, AV_BLUR, AV_SHARP, AV_RES, AV_FILA, AV_FPS, AV_LSH, AV_LRF, AV_LVOL, AV_VIG, AV_WEATHER, AV_UNLOCK, AV_HZ120, AV_HDR, AV_CMENU, AV_REPORT, AV_BACK, NADV };
static const char *gen_name(void) { return g_set.modo == 7 ? "MihawkGen" : g_set.modo == 6 ? "Lossless" : MODO_NAME[g_set.modo]; }
/* no menu: so 50% (com aviso de glitches) e 60% */
static const char *BLUR_NAME[] = {"Off", "Low", "Medium", "High"};
#define FX_PERF 49u   /* legenda + zona + sem conferencia geral */
#define FX_FULL 23u   /* (0026) Image fixes "Full" = as do Balanced */
#define FXWORD() (!g_guard ? 0x80000000u : g_hdr_now ? (g_hdr_guard ? (0x40000000u | FX_PERF) : 0x80000000u) : ((uint32_t)g_set.fx | ((uint32_t)g_set.blur << 8)))   /* HDR: so Performance, sem vetores, sem blur; hdr_guard=0: gerador puro */
static int g_menu_open, g_sel, g_page;
/* [unified] Guard efectivo: resolucion Off = sin Guard (ya era asi); si no, la opcion */
static int guard_eff(void) { return RES_VAL[g_res_boot] == 0 ? 0 : g_guard; }
/* [unified] pestana "VI-Patch" (pagina 4): solo existe si /data/vi-patch/vipatch.txt existe. Items: 0..n-1 = opciones, n = Reload, n+1 = Back (oculto) */
#define VPW 12   /* opciones visibles a la vez en el menu del juego (la pagina web las muestra todas) */
static int g_vp_off;
static int npages(void) { return vp_installed() ? 5 : 4; }
static int page_items(int p) { return p == 4 ? g_vp_n + 1 : p == 3 ? NFC : p == 2 ? NFX : p ? NADV : NMAIN; }
static void vp_refresh(void) { vp_load(); }
static int vp_win(void) {   /* ventana de opciones: que el seleccionado se vea */
  if (g_vp_n <= VPW) return g_vp_off = 0;
  if (g_sel < g_vp_n) { if (g_sel < g_vp_off) g_vp_off = g_sel; if (g_sel >= g_vp_off + VPW) g_vp_off = g_sel - VPW + 1; }
  if (g_vp_off > g_vp_n - VPW) g_vp_off = g_vp_n - VPW;
  if (g_vp_off < 0) g_vp_off = 0;
  return g_vp_off;
}
static char g_player_id[12] = "------";   /* ID fixo deste console (aparece no menu e vai no report) */
static int g_report_req;   /* "Report a problem" pedido no menu (o laco principal envia) */
static int g_ovmenu, g_ov_ready, g_ov_dirty;   /* menu bonito (modos com Guard): ativo / imagem enviada / redesenhar */
static char g_h1[64], g_h2[64]; static int g_hwarn;   /* explicacao do item selecionado (2 linhas) */
static int item_hidden(int page, int i) { if (page == 4) return i == g_vp_n;
  if (page == 0 && i == IT_GUARD && g_hdr_now) return 1;   /* HDR: solo Performance */   /* Back: con L1/R1 y O se vuelve */
  if (page == 1 && (i == AV_REPORT || i == AV_VIG || i == AV_WEATHER)) return 1;   /* [unified] clima y vignette: de VI-Patch */
    /* [unified] sin "Report a problem" (no soy el autor original) */
  if (page == 2) return g_ovmenu && i == AF_BACK; if (page == 3) return g_ovmenu && i == AC_BACK; return (g_ovmenu && (page ? i == AV_BACK : i == IT_CLOSE)) || (page && (i == AV_BLUR || i == AV_FIX) && g_hdr_now) || (page && i == AV_HDR) || (!page && i == IT_POWER) || (!page && i == IT_RELOAD && !g_ovmenu); }   /* IT_POWER: solo desde la pagina web (con el mando seria facil apagarlo sin querer) */   /* HDR: funciona sozinho (so avisa); sem opcao no menu */   /* no painel, o rodape ja diz Close/Back */
static char g_msg[64];

static void ui_build(void) {
  memset(g_ui, 0, sizeof g_ui);
  *(uint32_t *)g_ui = g_menu_open ? 1u : 0u;
  ((uint32_t *)g_ui)[3] = (uint32_t)g_hdr_now;   /* HDR: o painel do menu sai com o brilho reduzido */
  ((uint32_t *)g_ui)[2] = (g_ov_ready && g_menu_open) ? 1u : 0u;   /* menu bonito: a imagem do painel ja esta na GPU */
  ((uint32_t *)g_ui)[12] = FXWORD();   /* chaves do Guard + motion blur (os shaders leem a palavra 12) */
  fx_words((uint32_t *)g_ui + 4);       /* [unified] filtro de imagen: palabras 4..9 */
  g_ov_dirty = 1;
  char v[64]; const char *h1 = "", *h2 = "";
  ui_line(0, 5, g_page == 4 ? "  KURI - LPZ  >  VI-Patch" : g_page ? "  KURI - LPZ  >  More settings" : "  KURI - LPZ");
  ui_line(1, 3, "  60 FPS keeps running behind this menu");
  if (!g_page) {
    const struct preset *pr = &PRESETS[g_set.preset];
    ui_item(3, g_sel == IT_FG, "Frame generation", g_set.fg ? "On" : "Off");
    ui_item(4, g_sel == IT_GEN, "Generator", gen_name());
    if (!g_hdr_now) ui_item(8, g_sel == IT_GUARD, "Guard (character + text fixes)", guard_eff() ? "On" : "Off");
    ui_item(5, g_sel == IT_PRESET, "Preset", g_hdr_now ? "Performance (HDR)" : pr->name);
    char d[64];
    snprintf(d, sizeof d, "     %s", pr->d1); ui_line(6, 6, d);
    snprintf(d, sizeof d, "     %s", pr->d2); ui_line(7, 6, d);
    ui_action(9, g_sel == IT_ADV, "More settings  >");
    ui_action(10, g_sel == IT_CLOSE, "Save and close");
    switch (g_sel) {
    case IT_FG: h1 = "Turns 30 FPS into 60 FPS."; snprintf(v, sizeof v, "Quick on/off: hold %s", COMBOS[g_set.c_fg].name); h2 = v; break;
    case IT_GUARD: h1 = "Fixes the character, text and screen edges."; h2 = RES_VAL[g_res_boot] == 0 ? "Resolution Off already runs without Guard." : "Off = plain generator (no motion blur). At once."; break;
    case IT_GEN: h1 = "MihawkGen: built in, works for everyone.";
      h2 = lossless_ready() ? "Lossless: lighter on the console." : "Lossless: needs your Lossless Scaling files."; break;
    case IT_PRESET: h1 = "60 Hz or 120 Hz, with or without the filter."; h2 = "Custom: your own mix in More settings."; break;
    case IT_ADV: h1 = "Custom mix, resolution, lag, FPS counter,"; h2 = "game tweaks and shortcuts."; break;
    case IT_POWER: h1 = "Master switch: Off = LPZ does nothing."; h2 = "On again applies at the next game launch."; break;
    case IT_CLOSE: h1 = "Saves your settings and closes this menu."; break;
    }
  } else if (g_page == 4) {   /* [unified] VI-Patch */
    int o = vp_win(), cnt = g_vp_n - o < VPW ? g_vp_n - o : VPW;
    for (int i = 0; i < cnt; i++) ui_item(1 + i, g_sel == o + i, g_vp_name[o + i], g_vp_val[o + i] ? "On" : "Off");
    static char hs[64], hn[64];
    snprintf(hs, sizeof hs, "Switch VI-Patch options on or off.");
    if (g_vp_n > VPW) snprintf(hn, sizeof hn, "Options %d-%d of %d. VI-Patch reads them at game start.", o + 1, o + cnt, g_vp_n);
    else snprintf(hn, sizeof hn, "VI-Patch reads these when the game starts.");
    h1 = hs; h2 = hn;
  } else if (g_page == 2) {   /* [unified] filtro de imagen */
    ui_item(1, g_sel == AF_ON, "Sharpening", g_fx.on ? "On" : "Off");
    ui_item(2, g_sel == AF_MODE, "Sharpen mode", FXM_NAME[g_fx.mode]);
    ui_item(3, g_sel == AF_SHARP, "Sharpen", FXS_NAME[g_fx.sharp]);
    ui_action(4, g_sel == AF_COLORS, "Color adjustments  >");
    ui_action(5, g_sel == AF_RESET, "Reset to default");
    switch (g_sel) {
    case AF_ON: h1 = "Sharpens the final image. Color is separate."; h2 = RES_VAL[g_res_boot] == 0 ? "Not available with resolution Off." : "Works with any generator (HDR: no color)."; break;
    case AF_MODE: h1 = "Standard: strong, local-contrast sharpen."; h2 = "FSR (RCAS): AMD FSR1's sharpen pass, subtler."; break;
    case AF_SHARP: h1 = "Sharpens every frame (real and generated)."; h2 = "Takes effect right away."; break;
    case AF_RESET: h1 = "Sharpen back to 4 / Standard, colors to 0."; h2 = "The On/Off switch is not changed."; break;
    default: h1 = "Brightness, contrast, color, blacks, whites."; break;
    }
  } else if (g_page == 3) {   /* [unified] color */
    ui_item(1, g_sel == AC_COL, "Color filter", g_fx.col ? "On" : "Off");   /* [unified] */
    ui_item(2, g_sel == AC_BRI, "Brightness", fx_txt(0, g_fx.bri));
    ui_item(3, g_sel == AC_CON, "Contrast", fx_txt(1, g_fx.con));
    ui_item(4, g_sel == AC_SAT, "Saturation", fx_txt(2, g_fx.sat));
    ui_item(5, g_sel == AC_VIB, "Vibrance", fx_txt(3, g_fx.vib));
    ui_item(6, g_sel == AC_TMP, "Temperature", fx_txt(4, g_fx.tmp));
    ui_item(7, g_sel == AC_GAM, "Gamma", fx_txt(5, g_fx.gam));
    ui_item(8, g_sel == AC_BLK, "Blacks", fx_txt(6, g_fx.blk));
    ui_item(9, g_sel == AC_WHT, "Whites", fx_txt(7, g_fx.wht));
    ui_item(10, g_sel == AC_R, "Red", fx_txt(8, g_fx.r));
    ui_item(11, g_sel == AC_G, "Green", fx_txt(9, g_fx.g));
    ui_item(12, g_sel == AC_B, "Blue", fx_txt(10, g_fx.b));
    ui_action(13, g_sel == AC_RESET, "Reset colors");
    switch (g_sel) {
    case AC_COL: h1 = "On/Off for ALL the color adjustments below,"; h2 = "to compare with and without. Values are kept."; break;
    case AC_BLK: h1 = "+ lifts the shadows, - deepens the blacks."; break;
    case AC_WHT: h1 = "+ brighter whites, - softer highlights."; break;
    case AC_R: case AC_G: case AC_B: h1 = "Gain of one color channel."; break;
    case AC_RESET: h1 = "All color sliders back to 0."; break;
    default: h1 = "Left / right to change. 0 = no change."; break;
    }
  } else {
    ui_action(11, g_sel == AV_FILTER, "Image filter (sharpen + color)  >");
    { char rl[24]; res_label(g_set.res, rl, sizeof rl); snprintf(v, sizeof v, "%s%s", rl, g_set.res != g_res_boot ? " (restart)" : ""); }
    ui_item(1, g_sel == AV_FIX, "Image fixes", g_hdr_now ? "Light (HDR)" : g_set.fx == (int)FX_FULL ? "Full" : g_set.fx == (int)FX_PERF ? "Light" : "Custom");
    ui_item(2, g_sel == AV_BLUR, "Motion blur", g_hdr_now ? "Off (HDR)" : BLUR_NAME[g_set.blur]);
    ui_item(3, g_sel == AV_SHARP, "Sharpness", SHARP_NAME[g_set.sharp]);
    ui_item(4, g_sel == AV_RES, "Render resolution", v);
    ui_item(5, g_sel == AV_FILA, "Input lag", g_set.fila == 3 ? "Smoother" : g_set.fila ? "Lower lag" : "Unlimited");
    ui_item(6, g_sel == AV_FPS, "FPS counter", g_set.fps ? "On" : "Off");
    if (0) ui_item(7, g_sel == AV_HDR, "HDR mode", g_hdr_opt ? (g_hdr_opt != g_hdr_boot ? "Experimental (restart)" : "Experimental") : (g_hdr_opt != g_hdr_boot ? "Off (restart)" : "Off"));
    ui_item(12, g_sel == AV_HZ120, "120 Hz output", g_hz120 ? (g_hz120 != g_hz120_boot ? "On (restart)" : "On") : (g_hz120 != g_hz120_boot ? "Off (restart)" : "Off"));
    ui_item(7, g_sel == AV_UNLOCK, "FPS unlock (60 real)", g_unlock ? (g_unlock != g_unlock_boot ? "On (restart)" : "On") : (g_unlock != g_unlock_boot ? "Off (restart)" : "Off"));
    if (0) ui_item(9, g_sel == AV_WEATHER, "Built-in weather fix", g_weather ? (g_weather != g_weather_boot ? "On (restart)" : "On") : (g_weather != g_weather_boot ? "Off (restart)" : "Off"));
    if (0) ui_item(8, g_sel == AV_VIG, "Vignette", g_no_vig ? (g_no_vig != g_vig_boot ? "Off (restart)" : "Off") : (g_no_vig != g_vig_boot ? "On (restart)" : "On"));
    ui_item(8, g_sel == AV_LSH, "Low shadows", g_lsh ? (g_lsh != g_lsh_boot ? "On (restart)" : "On") : (g_lsh != g_lsh_boot ? "Off (restart)" : "Off"));
    ui_item(9, g_sel == AV_LRF, "Low reflections", g_lrf ? (g_lrf != g_lrf_boot ? "On (restart)" : "On") : (g_lrf != g_lrf_boot ? "Off (restart)" : "Off"));
    ui_item(13, g_sel == AV_LVOL, "Low volumetrics", g_lvol ? (g_lvol != g_lvol_boot ? "On (restart)" : "On") : (g_lvol != g_lvol_boot ? "Off (restart)" : "Off"));
    ui_item(10, g_sel == AV_CMENU, "Menu shortcut", COMBOS[g_set.c_menu].name);
    switch (g_sel) {
    case AV_RES: h1 = "Lower = lighter. Needs a game restart.";
      h2 = res_off(g_set.res) ? "Off: game default. Guard is off (plain generator)." : RES_VAL[g_set.res] <= 50 ? "WARNING: 50% is unstable, visual glitches." : RES_VAL[g_set.res] == 55 ? "55%: sharper than 50%, lighter than 60%." : "60% is the recommended value."; break;
    case AV_FIX: h1 = "Full: all image fixes (heavier).  Light: character"; h2 = "+ subtitle only.  Changing it switches to Custom."; break;
    case AV_BLUR: h1 = "Blurs moving scenery. Feels smoother."; h2 = "Changing it switches the preset to Custom."; break;
    case AV_SHARP: h1 = "Sharpens the image.  4 is the default."; break;
    case AV_FILA: h1 = "Lower lag: faster controls (default)."; h2 = "Smoother: steadier pacing, a bit more lag."; break;
    case AV_FPS: h1 = "Shows the frame rate in the corner."; break;
    case AV_WEATHER: h1 = "Rain, storms, fog and seasons (Classic fix)."; h2 = "Off: use VI-Patch's Weather fix. Needs a game restart."; break;
    case AV_HZ120: h1 = "Asks the TV for 120 Hz. Independent of FPS unlock."; h2 = "Needs a game restart."; break;
    case AV_UNLOCK: h1 = "With frame gen it only works well at 120 Hz."; h2 = "VI-Patch 60 FPS / 120 Hz win. Needs a game restart."; break;
    case AV_VIG: h1 = "The dark screen edges when driving/aiming."; h2 = "Off removes them. Needs a game restart."; break;
    case AV_HDR: h1 = "With PS5 HDR on: 60 FPS, fewer fixes."; h2 = "Turn PS5 HDR off for the best image."; break;
    case AV_CMENU: h1 = "Hold these buttons to open this menu."; h2 = "L3+R3 options avoid L1+R1 (cheat codes)."; break;
    case AV_LSH: h1 = "Shadow map at 1280: more GPU for frame gen."; h2 = "From HSgod's FPS unlocker. Needs a game restart."; break;
    case AV_LRF: h1 = "Reflection map 256 -> 128 (4x fewer pixels)."; h2 = "From HSgod's FPS unlocker. Needs a game restart."; break;
    case AV_LVOL: h1 = "Volumetric clouds and fog at low quality."; h2 = "From HSgod's FPS unlocker. Needs a game restart."; break;
    case AV_REPORT: h1 = "Only if something went wrong: sends the LPZ log."; { static char idl[48]; snprintf(idl, sizeof idl, "Your ID: %s  (tell it to the dev)", g_player_id); h2 = idl; } break;
    case AV_BACK: h1 = "Back to the main page."; break;
    }
  }
#if WEB_IN_GAME
  if ((g_page == 2 || g_page == 3) && fx_want_mode() != g_fx_mount_want) h2 = "Close the menu to apply the change (a few seconds).";   /* [unified] */
#endif
  if (g_page == 0 || g_page == 2) { char d[64]; snprintf(d, sizeof d, "  %s", h1); ui_line(12, 6, d); snprintf(d, sizeof d, "  %s", h2); ui_line(13, 6, d); }   /* [unified] la pagina de color usa esas filas */
  snprintf(g_h1, sizeof g_h1, "%s", h1); snprintf(g_h2, sizeof g_h2, "%s", h2);
  g_hwarn = g_page && ((g_sel == AV_RES && RES_VAL[g_set.res] <= 50) || g_sel == AV_HDR);
  ui_line(14, 3, "  D-pad: select/change  L1/R1: tabs  O: close");
  ui_line(15, 4, g_msg[0] ? g_msg : "");
}

/* ---- menu bonito: a vista (linhas do painel) a partir do estado do menu */
#ifndef LPZ_VERSION
#define LPZ_VERSION "v1.1"
#endif
#include "menu_draw.h"
static const char *combo_pretty(int i) {   /* "L1+R1+Right" -> "L1 + R1 + Right" */
  static char b[2][40]; static int k; char *o = b[k ^= 1]; const char *p = COMBOS[i].name; int n = 0;
  for (; *p && n < 36; p++) { if (*p == '+') { o[n++] = ' '; o[n++] = '+'; o[n++] = ' '; } else o[n++] = *p; }
  o[n] = 0; return o;
}
static void menu_view(struct md_view *v) {
  int n = 0; static char val[4][48];
  #define ROW(...) v->r[n++] = (struct md_row){__VA_ARGS__}
  const char *msg = g_msg; while (*msg == ' ') msg++;
  if (!g_page) {
    const struct preset *pr = &PRESETS[g_set.preset];
    int nvis = 0, kvis = -1;   /* pontos: os presets que aparecem (sem Custom; os do Lossless so com ele) */
    for (int i = 0; i < NPRESET; i++) { if (i == g_set.preset) kvis = nvis; nvis++; }   /* (0026) Custom entra nos pontos */
    ROW(MD_HEADER, 0, 0, 0, 0, 0, 0, "60 FPS keeps running behind this menu", LPZ_VERSION);
    if (g_web_view) ROW(MD_TOGGLE, g_sel == IT_POWER, (uint8_t)!g_payload_off, 0, 0, 0, 0, "Payload enabled (master switch)", 0);   /* [unified] solo en la web */
    if (g_web_view || g_ovmenu) ROW(MD_ACTION, g_sel == IT_RELOAD, 1, 0, 0, 0, (uint8_t)(g_fb_fx || g_fb_modo), (g_fb_fx || g_fb_modo) ? "Reload (retry what was suspended)" : "Reload", 0);   /* [unified] */
    if (g_ovmenu && !g_web_view && (g_fb_fx || g_fb_modo)) ROW(MD_HELP, 0, 0, 0, 0, 0, 1, fb_short(), 0);
    if (g_unlock && !g_hz120 && g_set.fg) ROW(MD_HELP, 0, 0, 0, 0, 0, 1, "Unlock + frame gen works well only at 120 Hz", 0);   /* [unified] */
    ROW(MD_TOGGLE, g_sel == IT_FG, (uint8_t)g_set.fg, 0, 0, 0, 0, "Frame generation", 0);
    ROW(MD_VALUE, g_sel == IT_GEN, 0, 0, 0, (uint8_t)!lossless_ready(), 0, "Generator", gen_name());
    if (!g_hdr_now) ROW(MD_TOGGLE, g_sel == IT_GUARD, (uint8_t)guard_eff(), 0, 0, (uint8_t)(RES_VAL[g_res_boot] == 0), 0, "Guard (character + text fixes)", 0);   /* [unified] */   /* cinza: Lossless indisponivel */
    if (g_hdr_now) {   /* HDR: so o Performance existe (as outras correcoes e o blur precisam dos vetores do jogo) */
      ROW(MD_PRESET, g_sel == IT_PRESET, 0, 1, 0, 0, 0, "Performance", 0);
      ROW(MD_DESC, 0, 0, 0, 0, 0, 0, "HDR mode: character + subtitle fix.", 0);
      ROW(MD_DESC, 0, 0, 0, 0, 0, 0, "Balanced and motion blur need SDR.", 0);
      ROW(MD_GAP, 0, 0, 40, 0, 0, 0, 0, 0);
    } else {
      ROW(MD_PRESET, g_sel == IT_PRESET, 0, (int8_t)nvis, (int8_t)kvis, 0, 0, pr->name, 0);
      ROW(MD_DESC, 0, 0, 0, 0, 0, 0, pr->d1, 0);
      ROW(MD_DESC, 0, 0, 0, 0, 0, 0, pr->d2, 0);
      ROW(MD_GAP, 0, 0, 24, 0, 0, 0, 0, 0);
    }
    ROW(MD_LINK, g_sel == IT_ADV, 0, 0, 0, 0, 0, "More settings", 0);
    if (*msg) { ROW(MD_HELP, 0, 0, 0, 0, 0, 1, msg, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, 0, "", 0); }
    else { ROW(MD_HELP, 0, 0, 0, 0, 0, 0, g_h1, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, 0, g_h2, 0); }
    ROW(MD_FOOTER, 0, 0, 0, 0, 0, 0, "Close", combo_pretty(g_set.c_menu));
  } else if (g_page == 4) {   /* [unified] VI-Patch: las opciones salen de su vipatch.txt */
    int o = g_web_view ? 0 : vp_win(), cnt = g_web_view ? g_vp_n : (g_vp_n - o < VPW ? g_vp_n - o : VPW);
    ROW(MD_HEADER, 0, 1, 0, 0, 0, 0, "VI-Patch", LPZ_VERSION);
    for (int i = 0; i < cnt; i++) ROW(MD_TOGGLE, g_sel == o + i, (uint8_t)g_vp_val[o + i], 0, 0, 0, 0, g_vp_name[o + i], 0);
    if (*msg) { ROW(MD_HELP, 0, 0, 0, 0, 0, 1, msg, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, 0, "", 0); }
    else { ROW(MD_HELP, 0, 0, 0, 0, 0, 0, g_h1, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, 0, g_h2, 0); }
    ROW(MD_FOOTER, 0, 0, 0, 0, 0, 0, "Back", 0);
  } else if (g_page == 2) {   /* [unified] filtro de imagen: nitidez + color, cualquier generador */
    int off = !g_fx.on;
    ROW(MD_HEADER, 0, 1, 0, 0, 0, 0, "Image filter", LPZ_VERSION);
    ROW(MD_TOGGLE, g_sel == AF_ON, (uint8_t)g_fx.on, 0, 0, 0, 0, "Sharpening", 0);
    ROW(MD_VALUE, g_sel == AF_MODE, 0, 0, 0, (uint8_t)off, 0, "Sharpen mode", FXM_NAME[g_fx.mode]);
    ROW(MD_VALUE, g_sel == AF_SHARP, 0, NFXS - 1, (int8_t)(g_fx.sharp - 1), (uint8_t)off, 0, "Sharpen", FXS_NAME[g_fx.sharp]);
    ROW(MD_LINK, g_sel == AF_COLORS, 3, 0, 0, 0, 0, "Color adjustments", 0);
    ROW(MD_ACTION, g_sel == AF_RESET, 1, 0, 0, 0, 0, "Reset to default", 0);   /* on = 1: sin confirmacion en la web */
    if (*msg) { ROW(MD_HELP, 0, 0, 0, 0, 0, 1, msg, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, 0, "", 0); }
    else { ROW(MD_HELP, 0, 0, 0, 0, 0, 0, g_h1, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, 0, g_h2, 0); }
    ROW(MD_FOOTER, 0, 0, 0, 0, 0, 0, "Back", 0);
  } else if (g_page == 3) {   /* [unified] color: por canal, negros y blancos */
    int off = 0;   /* el color es independiente de la nitidez */
    ROW(MD_HEADER, 0, 1, 0, 0, 0, 0, "Color", LPZ_VERSION);
    ROW(MD_TOGGLE, g_sel == AC_COL, (uint8_t)g_fx.col, 0, 0, (uint8_t)off, 0, "Color filter", 0);   /* [unified] */
    off = off || !g_fx.col;
    ROW(MD_VALUE, g_sel == AC_BRI, 0, 0, 0, (uint8_t)off, 0, "Brightness", fx_txt(0, g_fx.bri));
    ROW(MD_VALUE, g_sel == AC_CON, 0, 0, 0, (uint8_t)off, 0, "Contrast", fx_txt(1, g_fx.con));
    ROW(MD_VALUE, g_sel == AC_SAT, 0, 0, 0, (uint8_t)off, 0, "Saturation", fx_txt(2, g_fx.sat));
    ROW(MD_VALUE, g_sel == AC_VIB, 0, 0, 0, (uint8_t)off, 0, "Vibrance", fx_txt(3, g_fx.vib));
    ROW(MD_VALUE, g_sel == AC_TMP, 0, 0, 0, (uint8_t)off, 0, "Temperature (cool / warm)", fx_txt(4, g_fx.tmp));
    ROW(MD_VALUE, g_sel == AC_GAM, 0, 0, 0, (uint8_t)off, 0, "Gamma", fx_txt(5, g_fx.gam));
    ROW(MD_VALUE, g_sel == AC_BLK, 0, 0, 0, (uint8_t)off, 0, "Blacks (deeper / lifted)", fx_txt(6, g_fx.blk));
    ROW(MD_VALUE, g_sel == AC_WHT, 0, 0, 0, (uint8_t)off, 0, "Whites", fx_txt(7, g_fx.wht));
    ROW(MD_VALUE, g_sel == AC_R, 0, 0, 0, (uint8_t)off, 0, "Red", fx_txt(8, g_fx.r));
    ROW(MD_VALUE, g_sel == AC_G, 0, 0, 0, (uint8_t)off, 0, "Green", fx_txt(9, g_fx.g));
    ROW(MD_VALUE, g_sel == AC_B, 0, 0, 0, (uint8_t)off, 0, "Blue", fx_txt(10, g_fx.b));
    ROW(MD_ACTION, g_sel == AC_RESET, 1, 0, 0, 0, 0, "Reset colors", 0);
    if (*msg) { ROW(MD_HELP, 0, 0, 0, 0, 0, 1, msg, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, 0, "", 0); }
    else { ROW(MD_HELP, 0, 0, 0, 0, 0, 0, g_h1, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, 0, g_h2, 0); }
    ROW(MD_FOOTER, 0, 0, 0, 0, 0, 0, "Back", 0);
  } else {
    ROW(MD_HEADER, 0, 1, 0, 0, 0, 0, "More settings", LPZ_VERSION);   /* (0026) cabecalho baixo (on = 1) */
    ROW(MD_LINK, g_sel == AV_FILTER, 2, 0, 0, 0, 0, "Image filter (sharpen + color)", 0);   /* [unified] on = 2: la web abre la pagina 2 */
    if (!g_hdr_now) {
      ROW(MD_VALUE, g_sel == AV_FIX, 0, 0, 0, 0, 0, "Image fixes", g_set.fx == (int)FX_FULL ? "Full" : g_set.fx == (int)FX_PERF ? "Light" : "Custom");
      ROW(MD_VALUE, g_sel == AV_BLUR, 0, 3, (int8_t)(g_set.blur - 1), 0, 0, "Motion blur", BLUR_NAME[g_set.blur]);
    }
    snprintf(val[1], sizeof val[1], "%s", g_set.sharp ? (char[2]){(char)('0' + g_set.sharp), 0} : "Off");
    ROW(MD_VALUE, g_sel == AV_SHARP, 0, NSHARP - 1, (int8_t)(g_set.sharp - 1), 0, 0, "Sharpness", val[1]);
    res_label(g_set.res, val[0], sizeof val[0]);
    ROW(MD_VALUE, g_sel == AV_RES, 0, 3, (int8_t)(res_off(g_set.res) ? -1 : g_set.res), 0, (uint8_t)(g_set.res != g_res_boot || RES_VAL[g_set.res] <= 50), "Render resolution", val[0]);
    ROW(MD_GAP, 0, 0, 24, 0, 0, 0, 0, 0);
    ROW(MD_VALUE, g_sel == AV_FILA, 0, 0, 0, 0, 0, "Input lag", g_set.fila == 3 ? "Smoother" : g_set.fila ? "Lower lag" : "Unlimited");
    ROW(MD_TOGGLE, g_sel == AV_FPS, (uint8_t)g_set.fps, 0, 0, 0, 0, "FPS counter", 0);
    ROW(MD_TOGGLE, g_sel == AV_LSH, (uint8_t)g_lsh, 0, 0, 0, 0, "Low shadows", 0);
    ROW(MD_TOGGLE, g_sel == AV_LRF, (uint8_t)g_lrf, 0, 0, 0, 0, "Low reflections", 0);
    ROW(MD_TOGGLE, g_sel == AV_LVOL, (uint8_t)g_lvol, 0, 0, 0, 0, "Low volumetrics", 0);
    ROW(MD_TOGGLE, g_sel == AV_UNLOCK, (uint8_t)g_unlock, 0, 0, 0, 0, "FPS unlock (60 real FPS)", 0);
    ROW(MD_TOGGLE, g_sel == AV_HZ120, (uint8_t)g_hz120, 0, 0, 0, 0, "120 Hz output", 0);   /* [unified] */
    ROW(MD_VALUE, g_sel == AV_CMENU, 0, 0, 0, 1, 0, "Menu shortcut", combo_pretty(g_set.c_menu));
    if (*msg) { ROW(MD_HELP, 0, 0, 0, 0, 0, 1, msg, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, 0, "", 0); }
    else { ROW(MD_HELP, 0, 0, 0, 0, 0, 0, g_h1, 0); ROW(MD_HELP, 0, 0, 0, 0, 0, (uint8_t)g_hwarn, g_h2, 0); }
    ROW(MD_FOOTER, 0, 0, 0, 0, 0, 0, "Back", 0);
  }
  #undef ROW
  v->n = n; v->page = g_page; v->np = npages();
}

/* aplica no jogo o que vale na hora */
static void apply_live(pid_t pid) {
  /* menu aberto: frame gen em pausa (o quadro anterior nao e mexido -> o menu nao pisca); volta ao fechar */
  int32_t fg = g_set.fg && !g_vg_hold; uint32_t c1 = COMBOS[g_set.c_menu].mask, c2 = COMBOS[g_set.c_fg].mask;
  kernel_proc_copyin(pid, &fg, MH_STATE_ADDR + __builtin_offsetof(struct mh_state, fg_on), 4);
  kernel_proc_copyin(pid, &c1, MH_STATE_ADDR + __builtin_offsetof(struct mh_state, mask_c1), 4);
  kernel_proc_copyin(pid, &c2, MH_STATE_ADDR + __builtin_offsetof(struct mh_state, mask_c2), 4);
  int32_t fila = g_set.fila;
  kernel_proc_copyin(pid, &fila, MH_STATE_ADDR + __builtin_offsetof(struct mh_state, fila_max), 4);
  float sc = SHARP_VAL[g_set.sharp] < 0 ? 0.0f : exp2f(-SHARP_VAL[g_set.sharp]);
  kernel_proc_copyin(pid, &sc, MH_STATE_ADDR + __builtin_offsetof(struct mh_state, rc_scale), 4);
  uint32_t fxw = FXWORD();   /* chaves do Guard: valem desde o comeco, mesmo sem abrir o menu */
  kernel_proc_copyin(pid, &fxw, MH_STATE_ADDR + __builtin_offsetof(struct mh_state, ui) + 48, 4);
  { uint32_t fxw6[6]; fx_words(fxw6); kernel_proc_copyin(pid, fxw6, MH_STATE_ADDR + __builtin_offsetof(struct mh_state, ui) + 16, sizeof fxw6); }   /* [unified] filtro: vale al instante */
  uint32_t mo = (uint32_t)g_menu_open;
  kernel_proc_copyin(pid, &mo, MH_STATE_ADDR + __builtin_offsetof(struct mh_state, menu_open), 4);
}
static void ui_push(pid_t pid) {
  ui_build();
  kernel_proc_copyin(pid, g_ui, MH_STATE_ADDR + __builtin_offsetof(struct mh_state, ui), sizeof g_ui);
}

/* [unified] pagina 2 (filtro de imagen). Encender/apagar el filtro o pasar la nitidez de Off a un nivel cambia las listas de la GPU:
 * el injector remonta el pipe al cerrar el menu (lo detecta comparando con lo montado). Los deslizadores valen al instante. */
static int fx_step(int v, int d) { v += d; return v < -10 ? -10 : v > 10 ? 10 : v; }
static void fx_change(int sel, int d, uint32_t pressed) {   /* pagina 2 */
  switch (sel) {
  case AF_ON: if (g_fb_fx) { g_fb_fx = 0; susp_save(); g_fx.on = 0; } g_fx.on = !g_fx.on; snprintf(g_msg, sizeof g_msg, "  %s", g_fx.on ? "Sharpening on (switches in a moment)" : "Sharpening off"); break;
  case AF_MODE: g_fx.mode = !g_fx.mode; break;
  case AF_SHARP: g_fx.sharp = (g_fx.sharp + NFXS + d) % NFXS; break;
  case AF_COLORS: if (pressed & (BT_CROSS | BT_RIGHT)) { g_page = 3; g_sel = 0; } break;
  case AF_RESET: if (pressed & BT_CROSS) { fx_reset_all(); snprintf(g_msg, sizeof g_msg, "  Filter settings back to default"); } break;
  case AF_BACK: if (pressed & (BT_CROSS | BT_LEFT)) { g_page = 1; g_sel = AV_FILTER; } break;
  }
  settings_save();
}
static void fc_change(int sel, int d, uint32_t pressed) {   /* pagina 3 */
  switch (sel) {
  case AC_COL: g_fx.col = !g_fx.col; snprintf(g_msg, sizeof g_msg, "  %s", g_fb_fx ? "Filter suspended: use Reload" : g_hdr_now ? "Color needs SDR (HDR: sharpening only)" : g_fx.col ? "Color on (switches in a moment)" : "Color off"); break;   /* vale al instante: los colores van en las palabras de UI */
  case AC_BRI: g_fx.bri = fx_step(g_fx.bri, d); break;
  case AC_CON: g_fx.con = fx_step(g_fx.con, d); break;
  case AC_SAT: g_fx.sat = fx_step(g_fx.sat, d); break;
  case AC_VIB: g_fx.vib = fx_step(g_fx.vib, d); break;
  case AC_TMP: g_fx.tmp = fx_step(g_fx.tmp, d); break;
  case AC_GAM: g_fx.gam = fx_step(g_fx.gam, d); break;
  case AC_BLK: g_fx.blk = fx_step(g_fx.blk, d); break;
  case AC_WHT: g_fx.wht = fx_step(g_fx.wht, d); break;
  case AC_R: g_fx.r = fx_step(g_fx.r, d); break;
  case AC_G: g_fx.g = fx_step(g_fx.g, d); break;
  case AC_B: g_fx.b = fx_step(g_fx.b, d); break;
  case AC_RESET: if (pressed & BT_CROSS) { fx_reset_colors(); snprintf(g_msg, sizeof g_msg, "  Colors reset"); } break;
  case AC_BACK: if (pressed & (BT_CROSS | BT_LEFT)) { g_page = 2; g_sel = AF_COLORS; } break;
  }
  settings_save();
}
static void vp_change(int sel, uint32_t pressed) {   /* [unified] pagina 4: VI-Patch */
  if (sel < g_vp_n) {
    g_vp_val[sel] = !g_vp_val[sel];
    if (vp_save(sel)) { vp_refresh(); snprintf(g_msg, sizeof g_msg, "  Could not write vipatch.txt"); }
    else snprintf(g_msg, sizeof g_msg, "  %s: %s. Applies at the next game start", g_vp_name[sel], g_vp_val[sel] ? "on" : "off");
  }
}
/* muda o item 'sel' da pagina 'page' (botao: BT_RIGHT, BT_LEFT ou BT_CROSS). Usado pelo controle e pela pagina web. */
static void menu_change(int page, int sel, uint32_t pressed) {
  int d = (pressed & BT_RIGHT) ? 1 : (pressed & BT_LEFT) ? -1 : (pressed & BT_CROSS) ? 1 : 0;
  if (!d) return;
  g_msg[0] = 0;
  if (page == 4) vp_change(sel, pressed);   /* [unified] */
  else if (page == 2) fx_change(sel, d, pressed);
  else if (page == 3) fc_change(sel, d, pressed);
  else if (!page) switch (sel) {
  case IT_POWER:   /* [unified] interruptor general (web): se guarda ya; el injector se retira solo, el launcher no vuelve a tocar el juego */
    g_payload_off = !g_payload_off; settings_save();
    snprintf(g_msg, sizeof g_msg, g_payload_off ? "  Payload OFF. Fixes already in the game stay until restart" : "  Payload ON: starts with the next game launch");
    break;
  case IT_RELOAD: {   /* [unified] reintenta lo suspendido: borra la suspension y pide al launcher que reinicie el injector */
    g_fb_fx = g_fb_modo = 0; susp_save();
#if WEB_IN_GAME
    { FILE *rq = fopen("/data/lpz/reload.req", "w"); if (rq) fclose(rq); }
    snprintf(g_msg, sizeof g_msg, "  Reloading... the payload restarts in a few seconds");
#else
    snprintf(g_msg, sizeof g_msg, "  Nothing running: applies at the next game launch");
#endif
    } break;
  case IT_FG: g_set.fg = !g_set.fg; break;
  case IT_GUARD:   /* [unified] Guard opcional: vale al instante (palabra 12, bit 31) */
    if (RES_VAL[g_res_boot] == 0) snprintf(g_msg, sizeof g_msg, "  Resolution Off already runs without Guard");
    else { g_guard = !g_guard; snprintf(g_msg, sizeof g_msg, g_guard ? "  Guard on" : "  Guard off"); }
    break;
  case IT_GEN:
    if (!lossless_ready()) snprintf(g_msg, sizeof g_msg, "  Lossless needs your Lossless Scaling files");
    else { g_fb_modo = 0; susp_save(); g_set.modo = g_set.modo == 6 ? 7 : 6; snprintf(g_msg, sizeof g_msg, "  Generator changes when the menu closes"); }
    break;
  case IT_PRESET: if (g_hdr_now) snprintf(g_msg, sizeof g_msg, "  HDR: Performance only");
    else { preset_apply((g_set.preset + NPRESET + d) % NPRESET);
      if (g_unlock != g_unlock_boot || g_hz120 != g_hz120_boot) snprintf(g_msg, sizeof g_msg, "  FPS unlock / 120 Hz apply after game restart");
      else snprintf(g_msg, sizeof g_msg, "  Filter switches in a moment"); }
    break;   /* (0026) Custom no ciclo: fica com o que esta em More settings */
  case IT_ADV: if (pressed & (BT_CROSS | BT_RIGHT)) { g_page = 1; g_sel = g_hdr_now ? AV_SHARP : 0; } break;   /* (0026) HDR: os 2 primeiros ficam escondidos */
  case IT_CLOSE: if (pressed & BT_CROSS) { g_menu_open = 0; settings_save(); } break;
  } else switch (sel) {
  case AV_FILTER: if (pressed & (BT_CROSS | BT_RIGHT)) { g_page = 2; g_sel = 0; } break;   /* [unified] */
  case AV_FIX: if (g_hdr_now) snprintf(g_msg, sizeof g_msg, "  HDR: Light only"); else g_set.fx = g_set.fx == (int)FX_FULL ? (int)FX_PERF : (int)FX_FULL; break;
  case AV_BLUR: if (g_hdr_now) snprintf(g_msg, sizeof g_msg, "  HDR: motion blur needs SDR"); else g_set.blur = (g_set.blur + 4 + d) % 4; break;
  case AV_RES: g_set.res = (g_set.res + NRES + (d < 0 ? -1 : 1)) % NRES;   /* 50 -> 55 -> 60 -> Off */
    if (g_set.res != g_res_boot) snprintf(g_msg, sizeof g_msg, "  Resolution applies after game restart");
    break;
  case AV_SHARP: g_set.sharp = (g_set.sharp + NSHARP + d) % NSHARP; break;
  case AV_FILA: g_set.fila = g_set.fila == 2 ? 3 : 2; break;
  case AV_FPS: g_set.fps = !g_set.fps; break;
  case AV_HZ120: g_hz120 = !g_hz120; if (g_unlock && !g_hz120) snprintf(g_msg, sizeof g_msg, "  Unlock + frame gen works well only at 120 Hz"); else if (g_hz120 != g_hz120_boot) snprintf(g_msg, sizeof g_msg, "  120 Hz applies after game restart"); break;
  case AV_UNLOCK: g_unlock = !g_unlock; if (g_unlock && !g_hz120) snprintf(g_msg, sizeof g_msg, "  Unlock + frame gen works well only at 120 Hz");
    else if (g_unlock != g_unlock_boot) snprintf(g_msg, sizeof g_msg, "  FPS unlock applies after game restart"); break;
  case AV_WEATHER: g_weather = !g_weather; g_weather_raw = g_weather; if (g_weather != g_weather_boot) snprintf(g_msg, sizeof g_msg, "  Weather fix applies after game restart"); break;
  case AV_VIG: g_no_vig = !g_no_vig; if (g_no_vig != g_vig_boot) snprintf(g_msg, sizeof g_msg, "  Vignette applies after game restart"); break;
  case AV_HDR: g_hdr_opt = !g_hdr_opt; snprintf(g_msg, sizeof g_msg, "  HDR option applies after game restart"); break;
  case AV_CMENU: g_set.c_menu = (g_set.c_menu + NCOMBOS + d) % NCOMBOS;
    /* (v1.2.1) o atalho de liga/desliga acompanha a familia do atalho do menu: com L3+R3 no menu, nenhum dos dois usa L1+R1 */
    if (COMBOS[g_set.c_menu].mask & BT_L3) g_set.c_fg = (COMBOS[g_set.c_menu].mask & BT_RIGHT) ? 8 : 7;
    else if (COMBOS[g_set.c_fg].mask & BT_L3 || g_set.c_fg == g_set.c_menu) g_set.c_fg = g_set.c_menu == 1 ? 0 : 1;
    break;
  case AV_LSH: g_lsh = !g_lsh; if (g_lsh != g_lsh_boot) snprintf(g_msg, sizeof g_msg, "  Shadows apply after game restart"); break;
  case AV_LRF: g_lrf = !g_lrf; if (g_lrf != g_lrf_boot) snprintf(g_msg, sizeof g_msg, "  Reflections apply after game restart"); break;
  case AV_LVOL: g_lvol = !g_lvol; if (g_lvol != g_lvol_boot) snprintf(g_msg, sizeof g_msg, "  Volumetrics apply after game restart"); break;
  case AV_REPORT: if ((pressed & BT_CROSS) && !g_report_req) { g_report_req = 1; snprintf(g_msg, sizeof g_msg, "  Sending the log..."); } break;   /* (0025) */
  case AV_BACK: if (pressed & (BT_CROSS | BT_LEFT)) { g_page = 0; g_sel = IT_ADV; } break;
  }
  if (page >= 1 && page <= 3 && g_set.preset != PRESET_CUSTOM) g_set.preset = preset_guess();   /* [unified] tocar algo de More settings que no coincide -> Custom */
}

/* ---- maquina do controle: chamada a cada ~10 ms com os botoes crus (antes da mascara) */
static uint32_t g_prev_b;
static uint64_t g_hold_menu_ms, g_hold_fg_ms, g_repeat_ms;
static int g_combo_fired;
static void notify(const char *);
static uint32_t g_tab_arm;   /* [unified] L1 o R1 apretado SOLO: al soltarlo cambia de pestana */
static void menu_tab(int d) { int np = npages(); if (g_page >= np) g_page = 0; g_page = (g_page + np + d) % np; if (g_page == 4) { vp_refresh(); g_vp_off = 0; } g_sel = 0; while (g_sel < 23 && item_hidden(g_page, g_sel)) g_sel++; g_msg[0] = 0; }
static uint32_t g_taps;   /* (0020) botoes vistos pelo gancho do controle desde a ultima leitura (toque rapido) */
static void menu_tick(pid_t pid, uint32_t b, uint64_t now_ms, FILE *log) {
  uint32_t cm = COMBOS[g_set.c_menu].mask, cf = COMBOS[g_set.c_fg].mask;
  uint32_t cm2 = (cm & BT_L1) ? (BT_L3 | BT_R3 | BT_RIGHT) : 0;   /* (v1.2.1) segundo atalho do menu, sem L1+R1 */
  static int seen; if (!seen && b && log) { seen = 1; fprintf(log, "controle: botoes chegando (%#x)\n", b); }   /* diagnostico: menu que nao abre */
  uint32_t pressed = (b | g_taps) & ~g_prev_b;
  int changed = 0, live = 0;
  if (g_menu_open) {   /* [unified] pestanas: L1 = anterior, R1 = siguiente */
    uint32_t down = b | g_taps, sh = BT_L1 | BT_R1;
    uint32_t pr = pressed & sh;
    if ((pr == BT_L1 || pr == BT_R1) && !(down & ~pr)) g_tab_arm = pr;
    else if (g_tab_arm && (down & ~g_tab_arm)) g_tab_arm = 0;            /* se sumo otro boton: es un atajo */
    if (g_tab_arm && !(b & g_tab_arm) && !(pressed & g_tab_arm)) { menu_tab(g_tab_arm == BT_R1 ? 1 : -1); g_tab_arm = 0; changed = 1; }
  } else g_tab_arm = 0;
  /* combinacoes: segurar 400 ms */
  if ((b & cm) == cm || (cm2 && (b & cm2) == cm2)) { if (!g_hold_menu_ms) g_hold_menu_ms = now_ms; }
  else g_hold_menu_ms = 0;
  if ((b & cf) == cf) { if (!g_hold_fg_ms) g_hold_fg_ms = now_ms; }
  else g_hold_fg_ms = 0;
  if (!(b & (cm | cf | cm2))) g_combo_fired = 0;
  if (!g_combo_fired && g_hold_menu_ms && now_ms - g_hold_menu_ms >= 400) {
    g_combo_fired = 1; g_menu_open = !g_menu_open; g_msg[0] = 0; g_page = 0; g_sel = 0;
    if (!g_menu_open) settings_save();
    changed = live = 1;
    if (log) fprintf(log, "menu %s\n", g_menu_open ? "aberto" : "fechado");
  } else if (!g_combo_fired && g_hold_fg_ms && now_ms - g_hold_fg_ms >= 400) {
    g_combo_fired = 1; g_set.fg = !g_set.fg; settings_save();
    changed = live = 1;
    notify(g_set.fg ? "Kuri - LPZ: frame generation ON" : "Kuri - LPZ: frame generation OFF");
    if (log) fprintf(log, "atalho: frame gen %d\n", g_set.fg);
  } else if (g_menu_open && !(b & (BT_L1 | BT_R1 | BT_L3 | BT_R3))) {   /* (com os botoes do atalho apertados, nao navega) */
    /* navegacao (com repeticao ao segurar cima/baixo) */
    uint32_t nav = pressed;
    if (b & (BT_UP | BT_DOWN)) {
      if (pressed & (BT_UP | BT_DOWN)) g_repeat_ms = now_ms + 350;
      else if (now_ms >= g_repeat_ms) { nav |= b & (BT_UP | BT_DOWN); g_repeat_ms = now_ms + 120; }
    }
    int nit = page_items(g_page);
    if (nav & BT_UP) { do g_sel = (g_sel + nit - 1) % nit; while (item_hidden(g_page, g_sel)); changed = 1; }
    if (nav & BT_DOWN) { do g_sel = (g_sel + 1) % nit; while (item_hidden(g_page, g_sel)); changed = 1; }
    int d = (pressed & BT_RIGHT) ? 1 : (pressed & BT_LEFT) ? -1 : (pressed & BT_CROSS) ? 1 : 0;
    if (d) { changed = live = 1; menu_change(g_page, g_sel, pressed); }
    if (pressed & BT_CIRCLE) {                         /* O: na pagina avancada volta; na principal salva e fecha */
      if (g_page == 3) { g_page = 2; g_sel = AF_COLORS; changed = 1; }   /* [unified] */
      else if (g_page == 2) { g_page = 1; g_sel = AV_FILTER; changed = 1; }
      else if (g_page) { g_page = 0; g_sel = IT_ADV; changed = 1; }
      else { g_menu_open = 0; settings_save(); changed = live = 1; }
    }
    if (!g_menu_open && log) fprintf(log, "menu fechado (salvo)\n");
  }
  g_prev_b = b;
  if (live) apply_live(pid);
  if (changed) ui_push(pid);
}
