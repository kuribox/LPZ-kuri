/* LPZ Framegen - menu v1.2: desenha o painel inteiro (formas + texto Inter) numa imagem RGBA8 pre-multiplicada.
 * O shader do menu so mistura essa imagem por cima do quadro. O mesmo codigo roda no PC (bench/menu) para a previa.
 * Coordenadas em pixels de uma saida 4K. Puro C, sem dependencias. */
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "menu_font.h"

#define MD_MARGIN 60            /* borda transparente em volta do painel (sombra) */
#define MD_PW 1080              /* largura do painel */
#define MD_OW (MD_PW + 2 * MD_MARGIN)
#define MD_OH_MAX 1464          /* altura maxima da imagem */
#define MD_PAD 76               /* margem interna */

enum { MD_HEADER, MD_TOGGLE, MD_VALUE, MD_ACTION, MD_LINK, MD_SECTION, MD_PRESET, MD_DESC, MD_HELP, MD_FOOTER, MD_GAP };
struct md_row {
  uint8_t kind, sel, on;          /* sel: o cursor esta aqui; on: chave ligada */
  int8_t bar_n, bar_k;            /* barra de segmentos (resolucao, nitidez): n segmentos, k aceso; n = 0: sem barra */
  uint8_t dim_value, warn;        /* valor em cinza (atalhos); valor em laranja ("restart") */
  const char *label, *value;      /* HEADER: label = subtitulo, value = versao. PRESET: label = nome, bar_n/bar_k = pontos.
                                   * FOOTER: label = "Close"/"Back", value = texto a direita. GAP: bar_n = altura */
};
struct md_view { int n; int page; int np; struct md_row r[40]; };   /* np: numero de pestanas (5 con VI-Patch instalado) */   /* [unified] page: pestana activa (0 Main, 1 Settings, 2 Filter, 3 Color) */

/* ---------- pixels (pre-multiplicado, empacotado R | G<<8 | B<<16 | A<<24) ---------- */
static uint32_t *g_md_buf; static int g_md_w, g_md_h;
static int g_md_compact;   /* (0025) */
static inline void md_px(int x, int y, float r, float g, float b, float a) {   /* "over" com cor nao pre-multiplicada */
  if ((unsigned)x >= (unsigned)g_md_w || (unsigned)y >= (unsigned)g_md_h || a <= 0.0f) return;
  if (a > 1.0f) a = 1.0f;
  uint32_t *p = &g_md_buf[y * g_md_w + x], d = *p;
  float dr = (d & 255) / 255.0f, dg = ((d >> 8) & 255) / 255.0f, db = ((d >> 16) & 255) / 255.0f, da = (d >> 24) / 255.0f;
  float k = 1.0f - a;
  dr = r * a + dr * k; dg = g * a + dg * k; db = b * a + db * k; da = a + da * k;
  *p = (uint32_t)(dr * 255.0f + 0.5f) | (uint32_t)(dg * 255.0f + 0.5f) << 8 | (uint32_t)(db * 255.0f + 0.5f) << 16 | (uint32_t)(da * 255.0f + 0.5f) << 24;
}
static inline float md_clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }
/* distancia ate um retangulo arredondado (negativa dentro) */
static float md_sd_rrect(float px, float py, float x0, float y0, float x1, float y1, float rad) {
  float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f, hx = (x1 - x0) * 0.5f - rad, hy = (y1 - y0) * 0.5f - rad;
  float qx = fabsf(px - cx) - hx, qy = fabsf(py - cy) - hy;
  float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
  float in = qx > qy ? qx : qy; if (in > 0) in = 0;
  return sqrtf(ox * ox + oy * oy) + in - rad;
}
static void md_rrect(float x0, float y0, float x1, float y1, float rad, float r, float g, float b, float a) {
  for (int y = (int)y0 - 1; y <= (int)y1 + 1; y++) for (int x = (int)x0 - 1; x <= (int)x1 + 1; x++) {
    float d = md_sd_rrect(x + 0.5f, y + 0.5f, x0, y0, x1, y1, rad);
    md_px(x, y, r, g, b, a * md_clamp01(0.5f - d));
  }
}
static void md_rrect_stroke(float x0, float y0, float x1, float y1, float rad, float w, float r, float g, float b, float a) {
  for (int y = (int)y0 - 2; y <= (int)y1 + 2; y++) for (int x = (int)x0 - 2; x <= (int)x1 + 2; x++) {
    float d = fabsf(md_sd_rrect(x + 0.5f, y + 0.5f, x0, y0, x1, y1, rad)) - w * 0.5f;
    md_px(x, y, r, g, b, a * md_clamp01(0.5f - d));
  }
}
static void md_shadow(float x0, float y0, float x1, float y1, float rad, float blur, float a) {
  for (int y = (int)(y0 - blur); y <= (int)(y1 + blur); y++) for (int x = (int)(x0 - blur); x <= (int)(x1 + blur); x++) {
    float d = md_sd_rrect(x + 0.5f, y + 0.5f, x0, y0, x1, y1, rad);
    if (d < 0) continue;
    float t = 1.0f - md_clamp01(d / blur); md_px(x, y, 0, 0, 0, a * t * t);
  }
}
static void md_line(float ax, float ay, float bx, float by, float w, float r, float g, float b, float a) {   /* segmento grosso */
  float x0 = (ax < bx ? ax : bx) - w, x1 = (ax > bx ? ax : bx) + w, y0 = (ay < by ? ay : by) - w, y1 = (ay > by ? ay : by) + w;
  float vx = bx - ax, vy = by - ay, l2 = vx * vx + vy * vy;
  for (int y = (int)y0; y <= (int)y1; y++) for (int x = (int)x0; x <= (int)x1; x++) {
    float px = x + 0.5f - ax, py = y + 0.5f - ay, t = l2 > 0 ? md_clamp01((px * vx + py * vy) / l2) : 0;
    float dx = px - vx * t, dy = py - vy * t, d = sqrtf(dx * dx + dy * dy) - w * 0.5f;
    md_px(x, y, r, g, b, a * md_clamp01(0.5f - d));
  }
}
/* ---------- texto ---------- */
static int md_text_w(const struct mf_font *f, const char *s) {
  int w = 0; for (; *s; s++) { int c = (unsigned char)*s; if (c >= MF_FIRST && c <= MF_LAST) w += f->g[c - MF_FIRST].adv; } return w;
}
/* align: 0 esquerda, 1 direita (x = borda direita), 2 centro. y = linha de base */
static int md_text(const struct mf_font *f, int x, int y, const char *s, int align, float r, float g, float b, float a) {
  int w = md_text_w(f, s);
  if (align == 1) x -= w; else if (align == 2) x -= w / 2;
  for (; *s; s++) {
    int c = (unsigned char)*s; if (c < MF_FIRST || c > MF_LAST) continue;
    const struct mf_glyph *gl = &f->g[c - MF_FIRST];
    for (int j = 0; j < gl->h; j++) for (int i = 0; i < gl->w; i++) {
      uint8_t cov = MF_DATA[gl->off + j * gl->w + i];
      if (cov) md_px(x + gl->bx + i, y + gl->by + j, r, g, b, a * cov / 255.0f);
    }
    x += gl->adv;
  }
  return w;
}
/* linha de base para um texto centrado verticalmente em yc */
static int md_base(const struct mf_font *f, int yc) { return yc + (f->ascent - f->descent) / 2 - f->descent / 6; }

/* ---------- cores (tema naranja de Kuri - LPZ) ---------- */
#define C_WHITE 0.965f, 0.950f, 0.930f
#define C_TXT   0.900f, 0.870f, 0.840f
#define C_DIM   0.620f, 0.570f, 0.520f
#define C_FAINT 0.430f, 0.385f, 0.345f
#define C_ACC   0.980f, 0.520f, 0.140f
#define C_ACC_D 0.470f, 0.230f, 0.060f
#define C_GREEN 0.980f, 0.520f, 0.140f
#define C_OFF   0.300f, 0.250f, 0.210f
#define C_WARN  1.000f, 0.780f, 0.350f
#define C_DARK  0.105f, 0.060f, 0.020f
#define C_PANEL 0.066f, 0.052f, 0.042f
#define C_CARD  0.108f, 0.084f, 0.066f
#define C_CHIP  0.170f, 0.130f, 0.100f
#define C_LINE  0.200f, 0.160f, 0.125f

static void md_toggle(int xr, int yc, int on) {
  int w = 92, h = 46;
  if (on) md_rrect(xr - w, yc - h / 2, xr, yc + h / 2, h / 2, C_ACC, 1); else md_rrect(xr - w, yc - h / 2, xr, yc + h / 2, h / 2, C_OFF, 1);
  float kx = on ? xr - h / 2 : xr - w + h / 2;
  md_rrect(kx - 16, yc - 16, kx + 16, yc + 16, 16, on ? 1.0f : 0.80f, on ? 0.97f : 0.76f, on ? 0.93f : 0.72f, 1);
}
static void md_chevron(float x, float yc, int dir, float r, float g, float b, float a) {   /* dir: +1 ">" , -1 "<" */
  md_line(x - 6 * dir, yc - 13, x + 6 * dir, yc, 5, r, g, b, a); md_line(x + 6 * dir, yc, x - 6 * dir, yc + 13, 5, r, g, b, a);
}
static void md_key(int x, int y, int cross) {   /* boton del mando: X o circulo, dentro de un circulo */
  md_rrect_stroke(x, y, x + 52, y + 52, 26, 4, 0.82f, 0.78f, 0.74f, 1);
  if (cross) { md_line(x + 18, y + 18, x + 34, y + 34, 5, C_WHITE, 1); md_line(x + 34, y + 18, x + 18, y + 34, 5, C_WHITE, 1); }
  else md_rrect_stroke(x + 15, y + 15, x + 37, y + 37, 11, 4, C_WHITE, 1);
}
/* deslizador continuo: n pasos, k encendido (k < 0 = apagado) */
static void md_slider(int right, int yc, int n, int k) {
  int w = 230; float x0 = (float)(right - w);
  md_rrect(x0, yc - 5, x0 + w, yc + 5, 5, C_OFF, 1);
  float fr = (k < 0 || n <= 0) ? 0.0f : (float)(k + 1) / (float)n; if (fr > 1.0f) fr = 1.0f;
  float kx = x0 + 8 + (w - 16) * fr;
  if (fr > 0) md_rrect(x0, yc - 5, kx, yc + 5, 5, C_ACC, 1);
  md_rrect(kx - 11, yc - 11, kx + 11, yc + 11, 11, C_WHITE, 1);
}
static int g_md_rh = 100;   /* altura de cada fila de opcion: se ajusta para que la pagina quepa */
static int md_is_opt(int k) { return k == MD_TOGGLE || k == MD_VALUE || k == MD_ACTION || k == MD_LINK; }
static int md_row_h(const struct md_row *r) {
  switch (r->kind) {
    case MD_HEADER: return 240; case MD_SECTION: return 64; case MD_PRESET: return 210; case MD_DESC: return 46;
    case MD_HELP: return 54; case MD_FOOTER: return 104; case MD_GAP: return r->bar_n; default: return g_md_rh;
  }
}
static const char *const MD_TABS[5] = {"Main", "Settings", "Filter", "Color", "VI-Patch"};
/* desenha a vista inteira; devolve a altura usada da imagem (painel + margens) */
static int md_render(uint32_t *buf, int w, int h, const struct md_view *v) {
  g_md_buf = buf; g_md_w = w; g_md_h = h;
  int fixed = 0, nopt = 0;
  for (int i = 0; i < v->n; i++) { if (md_is_opt(v->r[i].kind)) nopt++; else { g_md_rh = 100; fixed += md_row_h(&v->r[i]); } }
  { int avail = h - 2 * MD_MARGIN - 56 - fixed; g_md_rh = nopt ? avail / nopt : 100; if (g_md_rh > 100) g_md_rh = 100; if (g_md_rh < 54) g_md_rh = 54; }
  g_md_compact = g_md_rh < 100;
  int ph = 0; for (int i = 0; i < v->n; i++) ph += md_row_h(&v->r[i]);
  ph += 56;
  if (ph > h - 2 * MD_MARGIN) ph = h - 2 * MD_MARGIN;
  float X0 = MD_MARGIN, Y0 = MD_MARGIN, X1 = X0 + MD_PW, Y1 = Y0 + ph;
  /* el fondo (sombra, panel, brillo, borde) solo cambia con la altura de la pagina: se dibuja una vez y se copia */
  static uint32_t base[MD_OW * MD_OH_MAX]; static int base_ph = -1;
  int cache = w == MD_OW && h == MD_OH_MAX;
  if (cache && base_ph == ph) memcpy(buf, base, sizeof base);
  else {
    memset(buf, 0, (size_t)w * h * 4);
    md_shadow(X0 + 6, Y0 + 18, X1 + 6, Y1 + 18, 40, 44, 0.60f);
    md_rrect(X0, Y0, X1, Y1, 40, C_PANEL, 0.965f);
    for (int y = (int)Y0; y < (int)Y0 + 260; y++)              /* brillo naranja en la parte de arriba */
      for (int x = (int)X0; x < (int)X1; x++) if (md_sd_rrect(x + 0.5f, y + 0.5f, X0, Y0, X1, Y1, 40) < 0) md_px(x, y, C_ACC, 0.13f * (1.0f - (y - Y0) / 260.0f));
    md_rrect_stroke(X0, Y0, X1, Y1, 40, 3, C_ACC, 0.30f);
    if (cache) { memcpy(base, buf, sizeof base); base_ph = ph; }
  }
  int x = (int)X0 + MD_PAD, xr = (int)X1 - MD_PAD, y = (int)Y0 + 36;
  int cx0 = (int)X0 + 40, cx1 = (int)X1 - 40;                   /* tarjeta de opciones */
  for (int i = 0; i < v->n; i++) {
    const struct md_row *r = &v->r[i]; int rh = md_row_h(r), yc = y + rh / 2;
    int first = md_is_opt(r->kind) && (i == 0 || !md_is_opt(v->r[i - 1].kind));
    int last = md_is_opt(r->kind) && (i == v->n - 1 || !md_is_opt(v->r[i + 1].kind));
    if (first) {   /* tarjeta: se calcula hasta la ultima fila de la tanda */
      int hh = 0; for (int j = i; j < v->n && md_is_opt(v->r[j].kind); j++) hh += md_row_h(&v->r[j]);
      md_rrect(cx0, y + 4, cx1, y + hh - 4, 28, C_CARD, 1);
    }
    switch (r->kind) {
    case MD_HEADER: {
      /* marca: cuadrado naranja con una K, "Kuri" blanco y "LPZ" naranja; a la derecha la version */
      md_rrect(x, y, x + 88, y + 88, 24, C_ACC, 1);
      md_text(&F_TITLE_B, x + 44, md_base(&F_TITLE_B, y + 44), "K", 2, C_DARK, 1);
      int tx = x + 112; tx += md_text(&F_TITLE_B, tx, y + 46, "Kuri", 0, C_WHITE, 1) + 14; md_text(&F_TITLE_B, tx, y + 46, "LPZ", 0, C_ACC, 1);
      if (r->label && !r->on) md_text(&F_DESC, x + 112, y + 86, r->label, 0, C_DIM, 1);
      else if (r->label) md_text(&F_DESC, x + 112, y + 86, r->label, 0, C_DIM, 1);
      if (r->value) {
        int vw = md_text_w(&F_VER, r->value) + 44;
        md_rrect(xr - vw, y + 10, xr, y + 62, 26, C_CHIP, 1); md_rrect_stroke(xr - vw, y + 10, xr, y + 62, 26, 2, C_ACC, 0.55f);
        md_text(&F_VER, xr - vw / 2, y + 44, r->value, 2, C_ACC, 1);
      }
      /* pestanas */
      int np = v->np > 4 ? 5 : 4; int ty = y + 110, th = 76, tw = (xr - x) / np;
      md_rrect(x, ty, xr, ty + th, 39, C_CHIP, 1);
      md_text(&F_KEYS, x - 34, md_base(&F_KEYS, ty + th / 2), "L1", 2, C_FAINT, 1); md_text(&F_KEYS, xr + 34, md_base(&F_KEYS, ty + th / 2), "R1", 2, C_FAINT, 1);
      int tws[5], tsum = 0; for (int t = 0; t < np; t++) { tws[t] = md_text_w(&F_LABEL, MD_TABS[t]) + 64; tsum += tws[t]; }   /* [unified] ancho segun el texto: "VI-Patch" no cabe en 1/5 */
      for (int t = 0, ax = x; t < np; t++) {
        tws[t] += (xr - x - tsum) / np; tw = tws[t]; int tx0 = ax, act = t == v->page; ax += tw;
        if (act) md_rrect(tx0 + 5, ty + 5, tx0 + tw - 5, ty + th - 5, 34, C_ACC, 1);
        md_text(&F_LABEL, tx0 + tw / 2, md_base(&F_LABEL, ty + th / 2), MD_TABS[t], 2, act ? 0.105f : 0.62f, act ? 0.060f : 0.57f, act ? 0.020f : 0.52f, 1);
      }
    } break;
    case MD_SECTION: md_text(&F_SMALL, x, yc + 10, r->label, 0, C_ACC, 1); break;
    case MD_TOGGLE: case MD_VALUE: case MD_ACTION: case MD_LINK: {
      if (r->sel) { md_rrect(cx0 + 8, y + 10, cx1 - 8, y + rh - 10, 22, C_ACC, 0.20f); md_rrect(cx0 + 8, y + 22, cx0 + 16, y + rh - 22, 4, C_ACC, 1); }
      if (!last) md_line((float)x, (float)(y + rh), (float)xr, (float)(y + rh), 2, C_LINE, 1);
      if (r->kind == MD_ACTION) {
        if (r->warn) md_rrect(cx0 + 8, y + 10, cx1 - 8, y + rh - 10, 22, C_ACC, r->sel ? 0.55f : 0.38f);
        { int hi = r->sel || r->warn; md_text(&F_LABEL, x, md_base(&F_LABEL, yc), r->label, 0, hi ? 1.0f : 0.98f, hi ? 1.0f : 0.52f, hi ? 1.0f : 0.14f, 1.0f); }
        md_chevron(xr - 8, yc, 1, C_ACC, 1);
        break;
      }
      md_text(&F_LABEL, x, md_base(&F_LABEL, yc), r->label, 0, r->sel ? 1.0f : 0.90f, r->sel ? 1.0f : 0.87f, r->sel ? 1.0f : 0.84f, 1.0f);
      if (r->kind == MD_TOGGLE) md_toggle(xr, yc, r->on);
      else if (r->kind == MD_LINK) md_chevron(xr - 8, yc, 1, C_ACC, 1);
      else if (r->kind == MD_VALUE && r->value) {
        int vw = md_text_w(&F_VALUE, r->value), pad = 26, ch = 52, vr = xr;
        int cw = vw + 2 * pad + (r->sel ? 56 : 0);
        md_rrect(vr - cw, yc - ch / 2, vr, yc + ch / 2, ch / 2, C_CHIP, 1);
        int tcx = vr - cw / 2;
        if (r->sel) { md_chevron(vr - cw + 26, yc, -1, C_ACC, 1); md_chevron(vr - 26, yc, 1, C_ACC, 1); }
        if (r->warn) md_text(&F_VALUE, tcx, md_base(&F_VALUE, yc), r->value, 2, C_WARN, 1);
        else if (r->dim_value) md_text(&F_VALUE, tcx, md_base(&F_VALUE, yc), r->value, 2, C_DIM, 1);
        else md_text(&F_VALUE, tcx, md_base(&F_VALUE, yc), r->value, 2, C_WHITE, 1);
        if (r->bar_n > 0) md_slider(vr - cw - 28, yc, r->bar_n, r->bar_k);
      }
    } break;
    case MD_PRESET: {
      int ch = 124, py = y + 14;
      md_rrect(x - 10, py, xr + 10, py + ch, 30, C_ACC_D, 1);
      if (r->sel) md_rrect_stroke(x - 10, py, xr + 10, py + ch, 30, 5, C_ACC, 1);
      md_text(&F_BIG, (x + xr) / 2, md_base(&F_BIG, py + ch / 2), r->label, 2, C_WHITE, 1);
      md_chevron(x + 40, py + ch / 2, -1, C_WHITE, r->sel ? 1.0f : 0.55f);
      md_chevron(xr - 40, py + ch / 2, 1, C_WHITE, r->sel ? 1.0f : 0.55f);
      int n = r->bar_n, k = r->bar_k, cx = (x + xr) / 2 - (n - 1) * 18;
      for (int j = 0; j < n; j++) {
        float rr = j == k ? 9 : 6, cxj = cx + j * 36, cy = py + ch + 40;
        if (j == k) md_rrect(cxj - rr, cy - rr, cxj + rr, cy + rr, rr, C_ACC, 1); else md_rrect(cxj - rr, cy - rr, cxj + rr, cy + rr, rr, C_OFF, 1);
      }
    } break;
    case MD_DESC: md_text(&F_DESC, x, md_base(&F_DESC, yc), r->label, 0, C_DIM, 1); break;
    case MD_HELP:
      if (r->warn) md_text(&F_KEYS, x, md_base(&F_KEYS, yc), r->label, 0, C_WARN, 1);
      else md_text(&F_KEYS, x, md_base(&F_KEYS, yc), r->label, 0, C_DIM, 1);
      break;
    case MD_FOOTER: {
      int ky = (int)Y1 - 92, kx = x;
      md_line((float)x, (float)(ky - 16), (float)xr, (float)(ky - 16), 2, C_LINE, 1);
      md_key(kx, ky, 1); kx += 70; kx += md_text(&F_KEYS, kx, md_base(&F_KEYS, ky + 26), "Select", 0, C_DIM, 1) + 54;
      md_key(kx, ky, 0); kx += 70; md_text(&F_KEYS, kx, md_base(&F_KEYS, ky + 26), r->label ? r->label : "Close", 0, C_DIM, 1);
      if (r->value) md_text(&F_KEYS, xr, md_base(&F_KEYS, ky + 26), r->value, 1, C_FAINT, 1);
    } break;
    default: break;
    }
    y += rh;
  }
  return ph + 2 * MD_MARGIN;
}
