"""Extrae el JS de la pagina web de web_menu.h y lo valida con node --check (un error de comillas rompe toda la pagina)."""
import re, subprocess, os, sys, tempfile
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'source', 'mihawk', 'web_menu.h'), encoding='utf8').read()
a = src.index('static const char WEB_HTML[] =')
b = src.index(';', src.index('setInterval(load,1500)', a))
body = src[a:b]
parts = re.findall(r'"((?:[^"\\]|\\.)*)"', body)


def unesc(s):
    out = []
    i = 0
    while i < len(s):
        c = s[i]
        if c == '\\' and i + 1 < len(s):
            n = s[i + 1]
            out.append({'n': '\n', 't': '\t', '"': '"', '\\': '\\', "'": "'"}.get(n, n))
            i += 2
        else:
            out.append(c)
            i += 1
    return ''.join(out)


TMP = os.path.join(tempfile.gettempdir(), 'lpz_web_check.js')
html = ''.join(unesc(p) for p in parts)
m = re.search(r'<script>(.*?)</script>', html, re.S)
js = m.group(1)
open(TMP, 'w', encoding='utf8').write(js)
print('html', len(html), 'js', len(js))
r = subprocess.run(['node', '--check', TMP], capture_output=True, text=True)
print('node --check rc', r.returncode, r.stderr[:500])
for k in ('r.on>1?r.on:1', 'r.on||confirm', 'j.page==3?2'):
    print(k, k in js)

sys.exit(r.returncode)
