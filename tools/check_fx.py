#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Comprueba fx_k.h (kernels del filtro de imagen compilados con psbc): ABI y cargas de descriptores como espera el injector
(lp_emit: user SGPR 0,1 = 0 y SGPR 2 = direccion de la tabla; tabla psbc de la pasada = imagen 32 B en +0x00, buffer UI 16 B en +0x20)."""
import re, os, struct, sys
t = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'source', 'mihawk', 'fx_k.h'), encoding='utf8').read()
ok = True
def chk(c, m):
    global ok; print(('OK   ' if c else 'FALLO'), m); ok &= bool(c)
for ph in (0, 1, 2):
    code = [int(x, 16) for x in re.search(r'FX%d_CODE\[\d+\] = \{(.*?)\};' % ph, t, re.S).group(1).split(',')]
    hi = re.search(r'FX%d_HI\[\d+\] = \{(.*?)\};' % ph, t, re.S).group(1).split(',')
    r2 = int(re.search(r'FX%d_R2 (0x[0-9a-f]+)u' % ph, t).group(1), 16)
    smem, i = [], 0
    while i < len(code) - 1:
        x = code[i]
        if (x >> 26) == 0x3d: smem.append(((x >> 18) & 0xff, (x >> 6) & 0x7f, (x & 0x3f) * 2, code[i + 1] & 0x1fffff)); i += 2
        else: i += 1
    chk(((r2 >> 1) & 31) == 3 and not (r2 & 1), 'FX%d: 3 user SGPR, sin scratch (rsrc2 %#x), %d bytes' % (ph, r2, len(code) * 4))
    chk((3, 0, 2, 0x0) in smem or any(o == 3 and b == 2 and off == 0 for o, d, b, off in smem), 'FX%d: s_load_dwordx8 desde s[2:3]+0x00 (imagen)' % ph)
    chk(any(o == 2 and b == 2 and off == 0x20 for o, d, b, off in smem), 'FX%d: s_load_dwordx4 desde s[2:3]+0x20 (buffer UI)' % ph)
    chk(len(hi) >= 1 and hi[0] != '', 'FX%d: %d palabra(s) con la parte alta de la direccion (se parchean al montar)' % (ph, len(hi)))
    words = [i for i, x in enumerate(code) if (x & 0xff80ffff) == 0xb0001234]
    chk(words == [int(h) for h in hi], 'FX%d: las palabras del marcador 0x1234 coinciden con FX%d_HI' % (ph, ph))
sys.exit(0 if ok else 1)
