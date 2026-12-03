#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Comprueba que los sitios que escriben a la vez LPZ-unified (source/shared/unlock.h) y VI-Patch llevan EXACTAMENTE los mismos
bytes (entonces el solape es inocuo: da igual quien escriba primero) y lista los sitios que solo escribe uno de los dos."""
import re, os, sys, struct
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VI = os.path.join(ROOT, 'ref', 'VI-Patch', 'src')
vp = open(os.path.join(VI, 'vipatch.c'), encoding='utf8', errors='ignore').read()
ph = open(os.path.join(VI, 'patches.h'), encoding='utf8', errors='ignore').read()
ul = open(os.path.join(ROOT, 'source', 'shared', 'unlock.h'), encoding='utf8', errors='ignore').read()

# --- VI-Patch: divisores (gHZK) y grupo "60 FPS"
vi_div = {int(m.group(1), 16): (m.group(2), m.group(3)) for m in
          re.finditer(r'\{\s*(0x[0-9A-Fa-f]+),\s*1,\s*"([0-9a-f]{2})",\s*"([0-9a-f]{2})"\s*\}', vp.split('gHZK[]')[1].split('};')[0])}
g60 = re.search(r'static const struct pline g0\[\]\s*=\s*\{(.*?)\n\};', ph, re.S).group(1)
vi60 = {int(m.group(1), 16): (m.group(3), m.group(4)) for m in
        re.finditer(r'\{\s*(0x[0-9a-fA-F]+),\s*(\d+),\s*"([0-9a-f]+)",\s*"([0-9a-f]+)"', g60)}

# --- LPZ-unified: divisores y limite (a 60 FPS)
our_div = {int(m.group(1), 16): ('%02x' % int(m.group(2), 16), '%02x' % int(m.group(3), 16)) for m in
           re.finditer(r'\{(0x[0-9a-f]+)u, 1, \{(0x[0-9a-f]+)\}, \{(0x[0-9a-f]+)\}, 0\}', ul.split('UL_DIV[6]')[1].split('};')[0])}
fps = 60
our_cap = {0x3f73e51: struct.pack('<BIB', 0xb8, fps, 0x90).hex(),
           0x40d2be1: struct.pack('<BIBB', 0xb8, fps, 0x66, 0x90).hex(),
           0x41ec831: '90' * 8}
bad = 0
print('divisores de flip-rate:')
for rva in sorted(set(vi_div) | set(our_div)):
    v, o = vi_div.get(rva), our_div.get(rva)
    same = v == o
    bad += (v is not None and o is not None and not same)
    print('  %#x  VI=%s  LPZ=%s  %s' % (rva, v, o, 'IDENTICO' if same else ('solo uno' if v is None or o is None else 'DIFERENTE')))
print('limite de FPS (a %d):' % fps)
for rva in sorted(set(vi60) | set(our_cap) | {0x3f73ecd}):
    v = vi60.get(rva, (None, None))[1]; o = our_cap.get(rva)
    if rva == 0x3f73ecd: o = 'b8b80b000090'
    tag = 'IDENTICO' if (v and o and v == o) else ('solo LPZ (gk: piso del timer)' if v is None else ('solo VI-Patch' if o is None else 'DIFERENTE'))
    bad += tag == 'DIFERENTE'
    print('  %#x  VI=%s  LPZ=%s  %s' % (rva, v, o, tag))
print('\nresultado:', 'ok (los sitios compartidos son identicos)' if not bad else 'FALLO: hay sitios compartidos con bytes distintos')
sys.exit(1 if bad else 0)
