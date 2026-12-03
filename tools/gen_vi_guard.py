#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Genera source/shared/vi_guard_gen.h desde las fuentes de VI-Patch: nombre y valor por defecto de cada opcion, y si es
incompatible con LPZ ('hard'). Con el codigo de LPZ en el .eh_frame ya no hay opciones que choquen por memoria; solo
queda 720p (la frame gen de LPZ solo admite 50/60 % de resolucion)."""
import os, sys
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
import plan_layout as pl
HARD = {'720p'}
g = pl.groups()
hard = HARD & set(g)
out = ['/* GENERADO por tools/gen_vi_guard.py desde ref/VI-Patch - no editar */\n#pragma once\n',
       'struct vi_grp { const char *name; unsigned char def, hard; };\n',
       'static const struct vi_grp VI_GRPS[] = {\n']
for k in sorted(g):
    out.append('  {"%s", %d, %d},\n' % (k, g[k][0], 1 if k in hard else 0))
out.append('};\n#define VI_NGRPS (sizeof VI_GRPS / sizeof VI_GRPS[0])\n')
open(os.path.join(here, '..', 'source', 'shared', 'vi_guard_gen.h'), 'w', newline='\n').write(''.join(out))
print('grupos:', len(g), ' incompatibles:', sorted(hard))
