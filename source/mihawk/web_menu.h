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
  int nit = page == 3 ? NFC : page == 2 ? NFX : page ? NADV : NMAIN; static int map[24]; for (int i = 0; i < 24; i++) map[i] = -1;
  static struct md_view v;
  g_page = page; g_web_view = 1;
  for (int i = 0; i < nit; i++) { g_sel = i; menu_view(&v); for (int r = 0; r < v.n; r++) if (v.r[r].sel && map[r] < 0) map[r] = i; }
  g_sel = sel; ui_build(); menu_view(&v); g_web_view = 0;
  char upd[24] = ""; { FILE *u = fopen("/data/lpz/update.txt", "r"); if (u) { if (fgets(upd, sizeof upd, u)) upd[strcspn(upd, "\r\n\"\\")] = 0; fclose(u); } }   /* versao nova (o launcher grava) */
  size_t L = (size_t)snprintf(o, n, "{\"page\":%d,\"sel\":%d,\"open\":%d,\"game\":%d,\"upd\":\"%s\",\"rows\":[", page, sel, g_menu_open, WEB_IN_GAME, upd);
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

static const char WEB_HTML[] =
"<!doctype html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>Kuri - LPZ</title><style>"
"body{margin:0;background:#0b0806;color:#e8e2dc;font:14px/1.25 'Segoe UI',system-ui,sans-serif;display:flex;justify-content:center}"
".p{width:100%;max-width:360px;margin:10px;padding:14px 16px 12px;border-radius:16px;background:linear-gradient(#2a1a0c,#120d09 120px);border:1px solid #ff8a1f33;box-sizing:border-box}"
".hd{display:flex;align-items:center;justify-content:space-between}.t{font-size:21px;font-weight:800}.t b{color:#ff8a1f}"
".ver{font-size:11px;padding:2px 9px;border-radius:14px;background:#ff8a1f40;border:1px solid #ff8a1fbf}.sub{color:#a08f80;margin:3px 0 8px;font-size:12px}"
".r{display:flex;align-items:center;justify-content:space-between;padding:7px 10px;margin:1px -10px;border-radius:10px;cursor:pointer;user-select:none}"
".r.s{background:#ff8a1f33;box-shadow:inset 0 0 0 1.5px #ff8a1fe0}.lb{color:#f5efe8}.v{display:flex;align-items:center;gap:10px;color:#dee2ea}"
".v .w{color:#ffb34d}.v .d{color:#8a7d70}.ar{color:#fff;font-size:16px;padding:0 4px;opacity:.9}.sg{display:flex;gap:4px}.sg i{width:14px;height:6px;border-radius:3px;background:#4a3d33}.sg i.a{background:#ff8a1f}"
".tg{width:38px;height:21px;border-radius:11px;background:#4a3d33;position:relative}.tg:after{content:'';position:absolute;top:3px;left:3px;width:15px;height:15px;border-radius:50%;background:#fff;transition:.15s}"
".tg.on{background:#ff8a1f}.tg.on:after{left:20px}.ps{margin:8px 0 3px;background:#a8530c;border-radius:12px;padding:10px 14px;display:flex;justify-content:space-between;align-items:center;font-size:17px;font-weight:700;cursor:pointer}"
".ps.s{box-shadow:0 0 0 2px #0b0806,0 0 0 4px #ff8a1f}.dots{text-align:center;margin:6px 0}.dots i{display:inline-block;width:8px;height:8px;border-radius:50%;background:#5e5047;margin:0 4px}.dots i.a{background:#ff8a1f;width:10px;height:10px;vertical-align:-1px}"
".ds{color:#a08f80;font-size:12px;margin:2px 0}.hp{color:#a08f80;font-size:12px;min-height:16px;margin:3px 0}.hp.w{color:#ffb34d}.gap{height:6px}"
".ft{display:flex;justify-content:space-between;color:#a08f80;font-size:12px;margin-top:10px;border-top:1px solid #ff8a1f22;padding-top:8px}.ft a{color:#ff8a1f;cursor:pointer}"
".up{display:block;background:#ff8a1f;color:#1a0d02;font-weight:700;text-decoration:none;padding:8px 12px;border-radius:10px;margin:0 0 10px}"
".note{color:#7a6c60;font-size:11px;text-align:center;margin-top:10px}</style></head><body><div class=p id=m>Loading...</div><script>"
"var P=0,S=0,busy=0;function q(u,o){return fetch(u,o).then(function(r){return r.json()})}"
"function load(){if(busy)return;q('/state?p='+P+'&s='+S).then(draw).catch(function(){})}"
"function act(i,k){busy=1;S=i;q('/act?p='+P+'&s='+i+'&k='+k,{method:'POST'}).then(function(j){busy=0;draw(j)}).catch(function(){busy=0})}"
"function ask(o){return true}function go(p,s){P=p;S=s;load()}function e(t){return String(t||'').replace(/[&<>]/g,function(c){return{'&':'&amp;','<':'&lt;','>':'&gt;'}[c]})}"
"function draw(j){var h='',R=j.rows;for(var n=0;n<R.length;n++){var r=R[n],c=r.s?' s':'',on=\"onclick='\";"
"if(r.k==0){h+=\"<div class=hd><div class=t><b>Kuri</b> - LPZ</div>\"+(r.v?\"<span class=ver>\"+e(r.v)+'</span>':'')+'</div><div class=sub>'+e(j.page?r.l:(j.game?'Changes apply in the game right away':'Game closed: changes apply when it starts'))+'</div>'}"
"else if(r.k==1)h+=\"<div class='r\"+c+\"' \"+on+\"act(\"+r.it+\",\\\"r\\\")'><span class=lb>\"+e(r.l)+\"</span><span class='tg\"+(r.on?' on':'')+\"'></span></div>\";"
"else if(r.k==2){var sg='';if(r.n>0){sg='<span class=sg>';for(var x=0;x<r.n;x++)sg+='<i'+(x<=r.b?' class=a':'')+'></i>';sg+='</span>'}"
"h+=\"<div class='r\"+c+\"' \"+on+\"sel(\"+r.it+\")'><span class=lb>\"+e(r.l)+\"</span><span class=v>\"+sg+\"<span class=ar onclick='event.stopPropagation();act(\"+r.it+\",\\\"l\\\")'>&#8249;</span><span class='\"+(r.w?'w':r.dim?'d':'')+\"'>\"+e(r.v)+\"</span><span class=ar onclick='event.stopPropagation();act(\"+r.it+\",\\\"r\\\")'>&#8250;</span></span></div>\"}"
"else if(r.k==3)h+=\"<div class='r\"+c+\"' \"+on+\"if(ask(\"+(r.on?1:0)+\"))act(\"+r.it+\",\\\"x\\\")'><span class=lb>\"+e(r.l)+'</span></div>';"
"else if(r.k==4)h+=\"<div class='r\"+c+\"' \"+on+\"go(\"+(r.on>1?r.on:1)+\",0)'><span class=lb>\"+e(r.l)+\"</span><span class=ar>&#8250;</span></div>\";"
"else if(r.k==6){var d='';for(var x=0;x<r.n;x++)d+='<i'+(x==r.b?' class=a':'')+'></i>';h+=\"<div class='ps\"+c+\"' \"+on+\"sel(\"+r.it+\")'><span onclick='event.stopPropagation();act(\"+r.it+\",\\\"l\\\")'>&#8249;</span>\"+e(r.l)+\"<span onclick='event.stopPropagation();act(\"+r.it+\",\\\"r\\\")'>&#8250;</span></div><div class=dots>\"+d+'</div>'}"
"else if(r.k==7)h+='<div class=ds>'+e(r.l)+'</div>';else if(r.k==8)h+=\"<div class='hp\"+(r.w?' w':'')+\"'>\"+e(r.l)+'</div>';else if(r.k==10)h+='<div class=gap></div>';"
"else if(r.k==9)h+='<div class=ft>'+(j.page?\"<a onclick='go(\"+(j.page==3?2:j.page==2?1:0)+\",\"+(j.page==3?3:j.page==2?0:3)+\")'>&#8249; Back</a>\":'<span>Menu in game: '+e(r.v)+'</span>')+'<span>Saved automatically</span></div>'}"
"if(j.upd)h=\"<a class=up href='https://github.com/Lilpez/LPZ-Framegen/releases/latest' target=_blank>Kuri - LPZ \"+e(j.upd)+\" is out. Download it on GitHub &#8250;</a>\"+h;"
"document.getElementById('m').innerHTML=h+'<div class=note>'+(j.game?'Changes apply in the game right away.':'')+'</div>'}"
"function sel(i){S=i;load()}load();setInterval(load,1500)</script></body></html>";

static void web_serve(int s) {
  static char req[4096]; size_t n = 0; struct timeval tv = {0, 300000}; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  while (n < sizeof req - 1) { ssize_t r = recv(s, req + n, sizeof req - 1 - n, 0); if (r <= 0) break; n += (size_t)r; req[n] = 0; if (strstr(req, "\r\n\r\n")) break; }
  req[n] = 0;
  static char body[16384]; size_t bl = 0; const char *ct = "application/json";
  if (!strncmp(req, "GET / ", 6) || !strncmp(req, "GET /? ", 7)) { ct = "text/html; charset=utf-8"; bl = sizeof WEB_HTML - 1; memcpy(body, WEB_HTML, bl); }
  else if (!strncmp(req, "GET /state?", 11) || !strncmp(req, "POST /act?", 10)) {
    web_before();
    int p = w_arg(req, "p="); if (p < 0 || p > 3) p = 0; int sl = w_arg(req, "s="); if (sl < 0 || sl >= (p == 3 ? NFC : p == 2 ? NFX : p ? NADV : NMAIN)) sl = 0;
    if (req[0] == 'P') {
      const char *k = strstr(req, "k="); char kc = k ? k[2] : 0;
      uint32_t bt = kc == 'r' ? BT_RIGHT : kc == 'l' ? BT_LEFT : kc == 'x' ? BT_CROSS : 0;
      int skip = (!p && (sl == IT_ADV || sl == IT_CLOSE)) || (p == 1 && (sl == AV_BACK || sl == AV_FILTER)) || (p == 2 && (sl == AF_BACK || sl == AF_COLORS)) || (p == 3 && sl == AC_BACK) || (p == 1 && sl == AV_REPORT);   /* paginas: na propria pagina */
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
}
