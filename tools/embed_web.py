#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Genera source/mihawk/web_html.h (la pagina web como cadena C) a partir de source/mihawk/web_page.html. El .html es la fuente; web_html.h se regenera en cada build."""
import os
HERE = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(HERE, '..', 'source', 'mihawk', 'web_page.html')
dst = os.path.join(HERE, '..', 'source', 'mihawk', 'web_html.h')
html = open(src, encoding='utf8').read().replace('\r\n', '\n')
out = ['/* generado por tools/embed_web.py desde web_page.html - no editar */', '#pragma once', 'static const char WEB_HTML[] =']
for line in html.split('\n'):
    if not line:
        continue
    esc = line.replace('\\', '\\\\').replace('"', '\\"')
    out.append('"' + esc + '\\n"')
out[-1] += ';'
data = '\n'.join(out) + '\n'
old = open(dst, encoding='utf8').read() if os.path.exists(dst) else ''
if old != data:
    open(dst, 'w', encoding='utf8', newline='\n').write(data)
size = len(html.encode('utf8'))
print('web_html.h: %d bytes de HTML' % size)
assert size < 15000, 'la pagina no cabe en el buffer de 16 KB de web_serve'
