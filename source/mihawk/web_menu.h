/* LPZ Framegen - o menu do jogo no navegador: http://<IP do PS5>:7979 (v1.2.1).
 * A pagina mostra as mesmas linhas do painel do jogo (menu_view) e cada toque chama a mesma menu_change do controle.
 * Com o jogo rodando quem atende e o injetor (muda na hora); com o jogo fechado, o launcher (grava no config).
 * Quem inclui define web_before() (antes de cada pedido) e web_after() (depois de uma mudanca). Sem threads: web_poll()
 * e chamada no laco de quem inclui e so atende se houver conexao esperando. */
#pragma once
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#define WEB_PORT 7979
static int g_web = -1;
static void web_before(void);
static void web_after(void);

static int web_open(void) {
  if (!g_network) return 0;   /* (0012) network=0: sem pagina */
  if (g_web >= 0) return 1;
  int s = socket(AF_INET, SOCK_STREAM, 0); if (s < 0) return 0;
  int one = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(WEB_PORT); a.sin_addr.s_addr = htonl(INADDR_ANY);
  if (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 4)) { close(s); return 0; }
  g_web = s; return 1;
}
static void web_close(void) { if (g_web >= 0) { close(g_web); g_web = -1; } }
/* IP do console na rede local (UDP "conectado" nao manda nada; so escolhe a interface) */
static int web_ip(char *out, size_t n) {
  if (!g_network) return 0;   /* (0012) sem pagina: os avisos nao mostram o endereco */
  int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return 0;
  struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(53); a.sin_addr.s_addr = inet_addr("1.1.1.1");
  int ok = 0;
  if (!connect(s, (struct sockaddr *)&a, sizeof a)) {
    struct sockaddr_in me; socklen_t l = sizeof me;
    if (!getsockname(s, (struct sockaddr *)&me, &l) && me.sin_addr.s_addr) { uint32_t v = ntohl(me.sin_addr.s_addr);
      snprintf(out, n, "%u.%u.%u.%u", v >> 24, (v >> 16) & 255, (v >> 8) & 255, v & 255); ok = 1; }
  }
  close(s); return ok;
}

static void w_send(int s, const char *p, size_t n) { while (n) { ssize_t w = send(s, p, n, 0); if (w <= 0) return; p += w; n -= (size_t)w; } }
static size_t w_js(char *o, size_t n, const char *t) {   /* texto JSON entre aspas */
  size_t L = 0; if (n < 3) return 0; o[L++] = '"';
  for (const char *p = t ? t : ""; *p && L < n - 8; p++) {
    unsigned char c = (unsigned char)*p;
    if (c == '"' || c == '\\') { o[L++] = '\\'; o[L++] = (char)c; } else if (c < 32) o[L++] = ' '; else o[L++] = (char)c;
  }
  o[L++] = '"'; o[L] = 0; return L;
}
/* estado da pagina 'page' com o item 'sel' marcado: as linhas do painel do jogo + o item de cada linha */
static size_t web_state(char *o, size_t n, int page, int sel) {
  int gp = g_page, gs = g_sel, od = g_ov_dirty, hw = g_hwarn; char h1[64], h2[64]; memcpy(h1, g_h1, 64); memcpy(h2, g_h2, 64);
  static uint8_t ui_keep[MH_UI_BYTES]; memcpy(ui_keep, g_ui, sizeof g_ui);
  int nit = page_items(page); static int map[40]; for (int i = 0; i < 40; i++) map[i] = -1;
  static struct md_view v;
  g_page = page; g_web_view = 1;
  for (int i = 0; i < nit; i++) { g_sel = i; menu_view(&v); for (int r = 0; r < v.n; r++) if (v.r[r].sel && map[r] < 0) map[r] = i; }
  g_sel = sel; ui_build(); menu_view(&v); g_web_view = 0;
  char upd[24] = ""; { FILE *u = fopen("/data/lpz/update.txt", "r"); if (u) { if (fgets(upd, sizeof upd, u)) upd[strcspn(upd, "\r\n\"\\")] = 0; fclose(u); } }   /* versao nova (o launcher grava) */
  size_t L = (size_t)snprintf(o, n, "{\"page\":%d,\"sel\":%d,\"open\":%d,\"game\":%d,\"upd\":\"%s\",\"np\":%d,\"err\":", page, sel, g_menu_open, WEB_IN_GAME, upd, npages());
  L += w_js(o + L, n - L, fb_msg()); L += (size_t)snprintf(o + L, n - L, ",\"rows\":[");
  for (int r = 0; r < v.n && L < n - 400; r++) {
    const struct md_row *w = &v.r[r];
    L += (size_t)snprintf(o + L, n - L, "%s{\"k\":%d,\"s\":%d,\"on\":%d,\"n\":%d,\"b\":%d,\"dim\":%d,\"w\":%d,\"it\":%d,\"l\":", r ? "," : "",
                          w->kind, w->sel, w->on, w->bar_n, w->bar_k, w->dim_value, w->warn, map[r]);
    L += w_js(o + L, n - L, w->label); L += (size_t)snprintf(o + L, n - L, ",\"v\":"); L += w_js(o + L, n - L, w->value);
    L += (size_t)snprintf(o + L, n - L, "}");
  }
  L += (size_t)snprintf(o + L, n - L, "]}");
  g_page = gp; g_sel = gs; g_ov_dirty = od; g_hwarn = hw; memcpy(g_h1, h1, 64); memcpy(g_h2, h2, 64); memcpy(g_ui, ui_keep, sizeof g_ui);
  return L;
}
static int w_arg(const char *q, const char *key) { const char *p = strstr(q, key); return p ? atoi(p + strlen(key)) : -1; }

#include "web_html.h"   /* [unified] la pagina vive en web_page.html (tools/embed_web.py genera web_html.h) */

static void web_serve(int s) {
  static char req[4096]; size_t n = 0; struct timeval tv = {0, 300000}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  while (n < sizeof req - 1) { ssize_t r = recv(s, req + n, sizeof req - 1 - n, 0); if (r <= 0) break; n += (size_t)r; req[n] = 0; if (strstr(req, "\r\n\r\n")) break; }
  req[n] = 0;
  static char body[16384]; size_t bl = 0; const char *ct = "application/json";
  if (!strncmp(req, "GET / ", 6) || !strncmp(req, "GET /? ", 7)) { ct = "text/html; charset=utf-8"; bl = sizeof WEB_HTML - 1; memcpy(body, WEB_HTML, bl); }
  else if (!strncmp(req, "GET /state?", 11) || !strncmp(req, "POST /act?", 10)) {
    web_before();
    int p = w_arg(req, "p="); if (p < 0 || p >= npages()) p = 0; if (p == 4) vp_refresh(); int sl = w_arg(req, "s="); if (sl < 0 || sl >= page_items(p)) sl = 0;   /* [unified] la lista de VI-Patch se relee en cada pedido */
    if (req[0] == 'P') {
      const char *k = strstr(req, "k="); char kc = k ? k[2] : 0;
      uint32_t bt = kc == 'r' ? BT_RIGHT : kc == 'l' ? BT_LEFT : kc == 'x' ? BT_CROSS : 0;
      int skip = (!p && (sl == IT_ADV || sl == IT_CLOSE)) || (p == 1 && (sl == AV_BACK || sl == AV_FILTER)) || (p == 2 && (sl == AF_BACK || sl == AF_COLORS)) || (p == 3 && sl == AC_BACK) || (p == 1 && sl == AV_REPORT) || (p == 4 && sl == g_vp_n + 1);   /* paginas: na propria pagina */
      if (bt && !skip) { int gp = g_page, gs = g_sel; menu_change(p, sl, bt); g_page = gp; g_sel = gs;
        if (!p && sl == IT_GEN && !g_menu_open && lossless_ready()) snprintf(g_msg, sizeof g_msg, "  Switching generator...");
        web_after(); }
    }
    bl = web_state(body, sizeof body, p, sl);
  } else { w_send(s, "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", 66); close(s); return; }
  char hd[200]; int hl = snprintf(hd, sizeof hd, "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nCache-Control: no-store\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", ct, bl);
  w_send(s, hd, (size_t)hl); w_send(s, body, bl); close(s);
}
/* atende o que estiver esperando; espera ate 'ms' por uma conexao */
static void web_poll(int ms) {
  if (g_web < 0) return;
  fd_set r; FD_ZERO(&r); FD_SET(g_web, &r); struct timeval tv = {ms / 1000, (ms % 1000) * 1000};
  if (select(g_web + 1, &r, NULL, NULL, &tv) > 0) { int c = accept(g_web, NULL, NULL); if (c >= 0) web_serve(c); }
  for (int more = 0; more < 4; more++) {   /* [unified] el navegador abre varias conexiones a la vez: se atienden las que esperan, sin volver al bucle del juego entre cada una */
    FD_ZERO(&r); FD_SET(g_web, &r); struct timeval t0 = {0, 0};
    if (select(g_web + 1, &r, NULL, NULL, &t0) <= 0) break;
    int c = accept(g_web, NULL, NULL); if (c < 0) break; web_serve(c); }
}
