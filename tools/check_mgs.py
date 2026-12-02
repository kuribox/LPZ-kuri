#!/usr/bin/env python3
"""Comprueba que lsfg_pipe_mgs.h = lsfg_pipe_mg.h + exactamente 2 pasos (boxcopy+rcas) y que cabe en las regiones del pipe."""
import re, os, sys
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'source', 'lsfg')
rd = lambda n: open(os.path.join(R, n), encoding='utf8', newline='').read().replace('\r\n', '\n')
a, b = rd('lsfg_pipe_mg.h'), rd('lsfg_pipe_mgs.h')
rows = lambda t, N: re.search(r'%s\[\] = \{\n(.*?)\n\};' % N, t, re.S).group(1).split('\n')
A, B = rows(a, 'MG_PASSES'), rows(b, 'MGS_PASSES')
ok = True
def chk(c, m):
    global ok; print(('OK   ' if c else 'FALLO'), m); ok &= bool(c)
chk(len(B) == len(A) + 2, 'MGS tiene %d pasos (MG %d + 2)' % (len(B), len(A)))
new = [i for i, r in enumerate(B) if 'nitidez real' in r]
chk(len(new) == 2 and new[1] == new[0] + 1, 'los 2 pasos nuevos son contiguos en %s' % new)
rest = [r for r in B if 'nitidez real' not in r]
chk(rest == A, 'el resto de pasos es identico a MG (mismo orden)')
i = new[0]
chk('vg_blur' in B[i - 1] and ',-2,' in B[i - 1].split('{')[2], 'justo despues del vg_blur del cuadro real: ' + B[i - 1][-40:])
chk('boxcopy' in B[i + 2] and B[i + 2].split('{')[2].startswith('-2,'), 'y antes de la restauracion del contador: ' + B[i + 2][-30:])
# pasos 'live' (modo 2) del tipo del boxcopy nuevo: dst=imagen 30 (rascunho) src=-2 ; rcas: src=30 dst=-2
chk(B[i].startswith('  {0, 2, 2, 0, 480, 270, "II", {30,-2,'), 'boxcopy: cuadro real -> rascunho 4K (480x270 grupos de 8x8 = 3840x2160)')
chk(B[i + 1].startswith('  {16, 2, 2, 0, 480, 270, "II", {30,-2,'), 'rcas: rascunho -> cuadro real, cap 0 (fuera de la lista doble y del xpush)')
# imagen 30 = rascunho lineal 3840x2160
im = re.search(r'MG_IMAGES\[\] = \{\n(.*?)\n\};', a, re.S).group(1).split('\n')
chk(im[30].strip().startswith('{0x1510000, 0x1fb0000, 3840, 2160, 56, 0}'), 'imagen 30 = RASC lineal 3840x2160: ' + im[30].strip())
# XPUSH
xa = re.search(r'MG_XPUSH\[(\d+)\] = \{(.*?)\};', a, re.S); xb = re.search(r'MGS_XPUSH\[(\d+)\] = \{(.*?)\};', b, re.S)
xa_l, xb_l = xa.group(2).split(','), xb.group(2).split(',')
chk(len(xb_l) == (len(A) + 2) * 8 == int(xb.group(1)), 'XPUSH: %d palabras' % len(xb_l))
chk(xb_l[:i * 8] == xa_l[:i * 8] and xb_l[i * 8:i * 8 + 16] == ['0x0'] * 16 and xb_l[i * 8 + 16:] == xa_l[i * 8:], 'XPUSH: 16 ceros insertados en %d, el resto igual (cada push fijo sigue con su paso)' % i)
# capacidad de las regiones: tablas (2 buffers x 3 variantes x npasses x table_sz) dentro de [TABLES, MARK)
hdr = re.search(r'lp_pipe MGS = \{\n(.*?)\n\};', b, re.S).group(1)
lines = hdr.splitlines()   # 1 = conteos, 2 = offsets, 3 = flujo y table_sz
tables, mark = [int(x, 16) for x in re.findall(r'0x[0-9a-f]+', lines[2])[:2]]
np_ = int(lines[1].split(',')[2])
tsz = int(lines[3].split(',')[4])
need = 2 * 3 * np_ * tsz
chk(np_ == len(B), 'npasses de la estructura = %d' % np_)
chk(need <= mark - tables, 'tablas: %d B <= region %d B' % (need, mark - tables))
dbl = 2 * np_ * tsz
chk(0x120000 + dbl <= 0x200000, 'tablas de la lista doble: %#x..%#x < 0x200000 (imagenes)' % (0x120000, 0x120000 + dbl))
sys.exit(0 if ok else 1)
