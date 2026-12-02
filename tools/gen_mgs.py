#!/usr/bin/env python3
"""Genera source/lsfg/lsfg_pipe_mgs.h a partir de lsfg_pipe_mg.h (que NO se toca).

MGS = el pipe MG (MihawkGen + Guard) con dos pasos extra para afilar el cuadro REAL, como hace Lossless en PC:
    boxcopy  GAME_CUR -> RASC          (copia del cuadro real al buffer lineal de trabajo)
    rcas     RASC     -> GAME_CUR      (RCAS de FSR1, MIT, sobre el cuadro real)
Van justo despues del vg_blur del cuadro real (el motion blur no deshace el afilado) y antes de que se
restauren los pixeles limpios bajo el contador/menu (el texto del HUD de LPZ no se afila).
Reutiliza kernels, imagenes, codigo, constantes, hipatch y pesos de MG (MG_*): solo cambian PASSES y XPUSH.
Uso: python tools/gen_mgs.py [fuerza_en_stops]   (por defecto 1.2 -> escala RCAS 2^-1.2 = 0.435)
"""
import re, struct, sys, os

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
SRC = os.path.join(ROOT, 'source', 'lsfg', 'lsfg_pipe_mg.h')
DST = os.path.join(ROOT, 'source', 'lsfg', 'lsfg_pipe_mgs.h')
STOPS = float(sys.argv[1]) if len(sys.argv) > 1 else 1.2
W, H = 3840, 2160
GAME_CUR = -2

t = open(SRC, encoding='utf8', newline='').read().replace('\r\n', '\n')

# ---- pasos
m = re.search(r'static const struct lp_pass MG_PASSES\[\] = \{\n(.*?)\n\};\n', t, re.S)
rows = m.group(1).split('\n')
row_re = re.compile(r'^\s*\{(\d+), (\d+), (\d+), (\d+), (\d+), (\d+), "(\w*)", \{([-\d,]+)\}, \{([\d,]+)\}\}, /\* (\w+) \*/$')
P = []
for r in rows:
    g = row_re.match(r)
    assert g, 'fila rara: ' + r
    P.append(dict(k=int(g[1]), mode=int(g[2]), nb=int(g[3]), cap=int(g[4]), gx=int(g[5]), gy=int(g[6]), ty=g[7],
                  ref=[int(x) for x in g[8].split(',')], push=[int(x) for x in g[9].split(',')], name=g[10]))
npass = len(P)
assert npass == int(re.search(r'MG_KERNELS, MG_IMAGES, MG_PASSES, MG_HIPATCH, MG_CONSTS, MG_CODE,\n\s*\d+, \d+, (\d+),', t)[1]), 'npasses'

# kernels usados
k_box = next(p['k'] for p in P if p['name'] == 'boxcopy')
k_rcas = next(p['k'] for p in P if p['name'] == 'rcas')
# rascunho lineal 4K: el destino del rcas del cuadro generado (cap 2) es el 3er buffer; su ENTRADA es el rascunho
rc_gen = next(p for p in P if p['name'] == 'rcas' and p['cap'] == 2)
RASC = rc_gen['ref'][0]
# punto de insercion: justo despues del vg_blur que escribe en el cuadro real (GAME_CUR, bind 4), antes del boxcopy que restaura
at = [i for i, p in enumerate(P) if p['name'] == 'vg_blur' and p['ref'][4] == GAME_CUR]
assert len(at) == 1, at
ins = at[0] + 1
assert P[ins]['name'] == 'boxcopy' and P[ins]['ref'][0] == GAME_CUR, 'el paso siguiente no es la restauracion del contador'
assert P[ins]['mode'] == 2

scale = struct.unpack('<I', struct.pack('<f', 2.0 ** -STOPS))[0]
new = [
    dict(k=k_box, mode=2, nb=2, cap=0, gx=W // 8, gy=H // 8, ty='II', ref=[RASC, GAME_CUR], push=[0, 0, 0, 0, W, H], name='boxcopy'),
    dict(k=k_rcas, mode=2, nb=2, cap=0, gx=W // 8, gy=H // 8, ty='II', ref=[RASC, GAME_CUR], push=[scale, 0, 0, 0, 0, 0], name='rcas'),
]
P2 = P[:ins] + new + P[ins:]


def fmt(p, tag=''):
    refs = (p['ref'] + [0] * 16)[:16]
    return '  {%d, %d, %d, %d, %d, %d, "%s", {%s}, {%s}}, /* %s%s */' % (
        p['k'], p['mode'], p['nb'], p['cap'], p['gx'], p['gy'], p['ty'], ','.join(map(str, refs)), ','.join(map(str, p['push'])), p['name'], tag)


out_rows = [fmt(p, ' [nitidez real]' if p in new else '') for p in P2]

# ---- XPUSH (8 dwords por paso)
mx = re.search(r'static const uint32_t MG_XPUSH\[(\d+)\] = \{(.*?)\};\n', t, re.S)
xp = [x.strip() for x in mx.group(2).split(',')]
assert len(xp) == npass * 8 == int(mx.group(1)), (len(xp), npass)
xp2 = xp[:ins * 8] + ['0x0'] * 16 + xp[ins * 8:]

# ---- struct lp_pipe
ms = re.search(r'static const struct lp_pipe MG = \{\n(.*?)\n\};\n', t, re.S)
body = ms.group(1)
body = body.replace('MG_PASSES', 'MGS_PASSES').replace('MG_XPUSH', 'MGS_XPUSH')
body, n = re.subn(r'(\n\s*\d+, \d+, )%d(, \d+, \d+, \d+,)' % npass, r'\g<1>%d\2' % (npass + 2), body, count=1)
assert n == 1

res = ('/* generado por tools/gen_mgs.py a partir de lsfg_pipe_mg.h - no editar.\n'
       ' * MihawkGen + Guard + nitidez del cuadro REAL (RCAS 2^-%.2f): boxcopy + rcas tras el vg_blur del cuadro real (paso %d). */\n'
       '#pragma once\n#include "lsfg_pipe_mg.h"\n'
       'static const struct lp_pass MGS_PASSES[] = {\n%s\n};\n'
       'static const uint32_t MGS_XPUSH[%d] = {%s};\n'
       'static const struct lp_pipe MGS = {\n%s\n};\n') % (STOPS, ins, '\n'.join(out_rows), len(xp2), ','.join(xp2), body)
open(DST, 'w', encoding='utf8', newline='\n').write(res)
print('lsfg_pipe_mgs.h: %d pasos (MG %d), insercion en %d, RASC=imagen %d, kernels boxcopy=%d rcas=%d, escala=%#x' % (npass + 2, npass, ins, RASC, k_box, k_rcas, scale))
