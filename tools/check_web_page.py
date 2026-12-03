# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Valida la pagina web (source/mihawk/web_page.html): sintaxis del JS (node --check) y, ademas, EJECUTA draw() con filas de ejemplo
y ejecuta los onclick generados con act/go/sel de mentira (un identificador que solo existe al construir la cadena rompe el clic en silencio).
Comprueba tambien que el boton Reload del aviso de error llame a act sobre la fila Reload."""
import re, subprocess, os, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
html = open(os.path.join(HERE, '..', 'source', 'mihawk', 'web_page.html'), encoding='utf8').read()
js = re.search(r'<script>(.*?)</script>', html, re.S).group(1)
tmp = tempfile.gettempdir()
jsf, hf = os.path.join(tmp, 'lpz_web.js'), os.path.join(tmp, 'lpz_web_harness.js')
open(jsf, 'w', encoding='utf8').write(js)
r = subprocess.run(['node', '--check', jsf], capture_output=True, text=True)
print('sintaxis del JS:', 'OK' if r.returncode == 0 else 'FALLO ' + r.stderr[:300])
if r.returncode:
    sys.exit(1)
harness = r'''
const out = {m: '', tabs: ''}, els = {};
function mkel(id) { return new Proxy({}, { set(t, k, v) { t[k] = v; if (id === 'm' && k === 'innerHTML') out.m = v; if (id === 'tabs' && k === 'innerHTML') out.tabs = v; return true; } }); }
global.document = {getElementById: (id) => els[id] || (els[id] = mkel(id))};
global.fetch = () => new Promise(() => {}); global.setInterval = () => 0; global.setTimeout = () => 0; global.clearTimeout = () => 0;
global.AbortController = function () { this.signal = {}; this.abort = () => {}; };
const src = require('fs').readFileSync(process.argv[2], 'utf8') + ';globalThis.__x = {draw, act, go, sel, getRL: () => RL};';
(0, eval)(src);
const rows = [
  {k:0,s:0,on:0,l:'t',v:'Kuri 1.0'}, {k:3,s:0,on:1,w:1,l:'Reload (retry what was suspended)',v:'',it:5}, {k:1,s:1,on:1,l:'Toggle',it:0},
  {k:2,s:0,on:0,n:4,b:2,l:'Val',v:'+3',it:2}, {k:2,s:0,on:0,n:0,b:0,w:1,l:'Warn',v:'x',it:3}, {k:3,s:0,on:1,l:'Reset to default',v:'',it:4},
  {k:6,s:0,on:0,n:3,b:1,l:'Balanced',v:'',it:2}, {k:7,l:'desc'}, {k:8,l:'help',w:1}, {k:8,l:''}, {k:10}, {k:9,l:'Close',v:'L1'}, {k:4,l:'link',on:2,it:3}];
let bad = 0;
for (const page of [0, 1, 2, 3, 4]) {
  for (const err of ['', 'Suspended after a problem: Lossless. Your settings were kept. Press Reload to try again.']) {
    const calls = [];
    const fake = {act: (...a) => calls.push(['act', ...a]), go: (...a) => calls.push(['go', ...a]), sel: (...a) => calls.push(['sel', ...a])};
    global.__x.draw({page, np: 5, game: 1, err, rows});
    const hs = [...(out.m + out.tabs).matchAll(/onclick='([^']*)'/g)].map(m => m[1]);
    for (const code of hs) {
      try { calls.length = 0; new Function('act', 'go', 'sel', 'RL', 'event', code)(fake.act, fake.go, fake.sel, global.__x.getRL(), {stopPropagation() {}}); }
      catch (e) { console.log('FALLO al ejecutar onclick:', code, String(e)); bad++; }
    }
    if (err) {
      const m = out.m.match(/class='btn w' onclick='([^']*)'/);
      if (!m) { console.log('FALLO: falta el boton Reload del aviso de error'); bad++; }
      else { const c = []; new Function('act', 'RL', m[1])((...a) => c.push(a), global.__x.getRL()); if (!(c.length === 1 && c[0][0] === 5 && c[0][1] === 'x')) { console.log('FALLO: el boton Reload no llama a act(5, "x")', JSON.stringify(c)); bad++; } }
    }
    console.log('pagina', page, err ? '(con error)' : '', ':', hs.length, 'onclick ejecutados');
  }
}
process.exit(bad ? 1 : 0);
'''
open(hf, 'w', encoding='utf8').write(harness)
r = subprocess.run(['node', hf, jsf], capture_output=True, text=True)
print(r.stdout.strip())
if r.returncode:
    print(r.stderr[:500])
sys.exit(r.returncode)
