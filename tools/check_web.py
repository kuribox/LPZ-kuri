"""Extrae el JS de la pagina web de web_menu.h y lo valida: sintaxis (node --check) y, ademas, ejecuta draw() con filas de ejemplo
y EJECUTA los onclick generados con act/go/sel de mentira (un identificador que solo existe al construir la cadena, como un `r.on`
dentro del onclick, rompe el clic en silencio)."""
import re, subprocess, os, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, '..', 'source', 'mihawk', 'web_menu.h'), encoding='utf8').read()
a = src.index('static const char WEB_HTML[] =')
b = src.index(';', src.index('setInterval(load,1500)', a))
parts = re.findall(r'"((?:[^"\\]|\\.)*)"', src[a:b])


def unesc(s):
    out, i = [], 0
    while i < len(s):
        c = s[i]
        if c == '\\' and i + 1 < len(s):
            out.append({'n': '\n', 't': '\t'}.get(s[i + 1], s[i + 1]))
            i += 2
        else:
            out.append(c)
            i += 1
    return ''.join(out)


html = ''.join(unesc(p) for p in parts)
js = re.search(r'<script>(.*?)</script>', html, re.S).group(1)
tmp = tempfile.gettempdir()
jsf, hf = os.path.join(tmp, 'lpz_web.js'), os.path.join(tmp, 'lpz_web_harness.js')
open(jsf, 'w', encoding='utf8').write(js)
r = subprocess.run(['node', '--check', jsf], capture_output=True, text=True)
print('sintaxis del JS:', 'OK' if r.returncode == 0 else 'FALLO ' + r.stderr[:300])
if r.returncode:
    sys.exit(1)
harness = r'''
const calls = [], out = {html: ''};
global.document = {getElementById: () => ({set innerHTML(v) { out.html = v; }})};
global.fetch = () => new Promise(() => {}); global.setInterval = () => 0;
let asked = 0; global.confirm = () => { asked++; return false; };
const src = require('fs').readFileSync(process.argv[2], 'utf8') + ';globalThis.__draw = draw; globalThis.__fns = {act, go, sel};';
(0, eval)(src);
// act/go/sel de mentira que registran la llamada (las funciones reales hacen fetch)
const rows = [
  {k:0,s:0,on:0,l:'t',v:'v'}, {k:3,s:1,on:1,l:'Reset',v:'',it:4}, {k:3,s:0,on:0,l:'Report a problem',v:'',it:12},
  {k:4,s:0,on:3,l:'Color adjustments',it:3}, {k:1,s:0,on:1,l:'Toggle',it:0}, {k:2,s:0,on:0,n:0,b:0,l:'Val',v:'+3',it:2}, {k:9,s:0,on:0,l:'',v:''}];
let bad = 0;
for (const page of [0, 1, 2, 3]) {
  global.__draw({page, rows});
  const hs = [...out.html.matchAll(/onclick='([^']*)'/g)].map(m => m[1]);
  for (const code of hs) {
    try {
      calls.length = 0; asked = 0;
      new Function('act', 'go', 'sel', 'event', code)((...a) => calls.push(['act', ...a]), (...a) => calls.push(['go', ...a]), (...a) => calls.push(['sel', ...a]), {stopPropagation() {}});
      if (/act\(4,"x"\)/.test(code) && !(calls.length && calls[0][0] === 'act' && asked === 0)) { console.log('FALLO: el boton Reset pide confirmacion o no llama a act:', code, JSON.stringify(calls), asked); bad++; }
      if (/act\(12,"x"\)/.test(code) && asked !== 1) { console.log('FALLO: Report a problem deberia pedir confirmacion:', code); bad++; }
    } catch (e) { console.log('FALLO al ejecutar onclick:', code, String(e)); bad++; }
  }
  console.log('pagina', page, ':', hs.length, 'onclick ejecutados');
}
process.exit(bad ? 1 : 0);
'''
open(hf, 'w', encoding='utf8').write(harness)
r = subprocess.run(['node', hf, jsf], capture_output=True, text=True)
print(r.stdout.strip())
if r.returncode:
    print(r.stderr[:500])
sys.exit(r.returncode)
