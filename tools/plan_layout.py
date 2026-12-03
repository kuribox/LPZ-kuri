#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Busca la ubicacion estatica de codigo propio que menos parches de VI-Patch pise (prioridad: 0 por defecto-ON).
uso: plan_layout.py [tam_blob] [tam_cave3]"""
import sys, os, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_regions as cr

def groups():
    t = cr.read('patches.h'); arrs = {}
    for m in re.finditer(r'static const struct pline (\w+)\[\]\s*=\s*\{(.*?)\n\};', t, re.S):
        arrs[m.group(1)] = [(int(s.group(1), 16), int(s.group(2))) for s in re.finditer(r'\{\s*(0x[0-9a-fA-F]+),\s*(\d+),', m.group(2))]
    out = {}
    for m in re.finditer(r'\{"([^"]+)",\s*(\d),\s*[^,]+,\s*(\w+)\}', t.split('GROUPS[]')[1]):
        out[m.group(1)] = (int(m.group(2)), [(a, a + n) for a, n in arrs.get(m.group(3), [])])
    # cuevas de radio fuera de tabla: se atribuyen a 'Custom radio' (opcional)
    extra = [(0x8F6B9A0, 0x8F6B9A0 + 591), (0x8F6AE70, 0x8F6AE70 + 312), (0x8F6B600, 0x8F6B600 + 179), (0x8F6AFE0, 0x8F6AFE0 + 20)]
    d, r = out.get('Custom radio', (0, []))
    out['Custom radio'] = (d, r + extra)
    return out

def hits(g, a, n):
    on, opt = set(), set()
    for name, (d, rs) in g.items():
        if any(s < a + n and a < e for s, e in rs):
            (on if d else opt).add(name)
    return on, opt

def best(g, n, lo=0x8F69300, hi=0x8F6C000, avoid=()):
    cands = []
    for a in range(lo, hi - n + 1, 16):
        if any(s < a + n and a < s + sz for s, sz in avoid): continue
        on, opt = hits(g, a, n)
        cands.append((len(on), len(opt), a, on, opt))
    cands.sort(key=lambda c: (c[0], c[1], c[2]))
    return cands

if __name__ == '__main__':
    nb = int(sys.argv[1]) if len(sys.argv) > 1 else 3984
    nc = int(sys.argv[2]) if len(sys.argv) > 2 else 305
    g = groups()
    print('grupos VI:', len(g), ' default-ON:', sorted(k for k, v in g.items() if v[0]))
    for label, n, avoid in (('blob', nb, ()),):
        c = best(g, n)[:3]
        for k_on, k_opt, a, on, opt in c:
            print('%s %5d B @%#x..%#x  default-ON pisados=%d opcionales pisados=%d %s' % (label, n, a, a + n, k_on, k_opt, sorted(opt)))
    b = best(g, nb)[0]
    for k_on, k_opt, a, on, opt in best(g, nc, avoid=[(b[2], nb)])[:3]:
        print('cave3 %5d B @%#x..%#x  default-ON pisados=%d opcionales pisados=%d %s' % (nc, a, a + nc, k_on, k_opt, sorted(opt)))
