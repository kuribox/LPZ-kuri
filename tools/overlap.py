# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Extract (rva,len,orig,new) patch sites from each upstream and report overlaps against VI-Patch."""
import re, sys, json, collections
U = 'ref/'
def vip():
    t = open(U+'VI-Patch/src/patches.h', encoding='utf8').read()
    groups = {}
    # group arrays -> name via GROUPS table
    arrs = {}
    for m in re.finditer(r'static const struct pline (\w+)\[\]\s*=\s*\{(.*?)\n\};', t, re.S):
        sites = []
        for s in re.finditer(r'\{(0x[0-9a-fA-F]+),\s*(\d+),\s*"([0-9a-fA-F]*)",\s*"([0-9a-fA-F]*)"', m.group(2)):
            sites.append((int(s.group(1),16), int(s.group(2)), s.group(3)[:2*int(s.group(2))], s.group(4)[:2*int(s.group(2))]))
        arrs[m.group(1)] = sites
    for m in re.finditer(r'\{"([^"]+)",\s*(\d),\s*([^,]+),\s*(\w+)\}', t.split('GROUPS[]')[1]):
        groups[m.group(1)] = (int(m.group(2)), arrs.get(m.group(4), []))
    return groups
def cform(path):
    """{0xRVA[u], N, {bytes}, {bytes}} style tables (LPZ/gk-lpz boot3)."""
    t = open(path, encoding='utf8', errors='ignore').read()
    out = []
    for m in re.finditer(r'\{\s*(0x[0-9a-fA-F]+)u?,\s*(\d+),\s*\{([^}]*)\},\s*\{([^}]*)\}', t):
        h = lambda s: ''.join('%02x' % int(x,16) for x in re.findall(r'0x[0-9a-fA-F]+', s))
        out.append((int(m.group(1),16), int(m.group(2)), h(m.group(3)), h(m.group(4))))
    return out
def overlaps(a, b):
    r = []
    for x in a:
        for y in b:
            if x[0] < y[0]+y[1] and y[0] < x[0]+x[1]:
                r.append((x, y))
    return r
G = vip()
print('VI-Patch groups:', len(G), 'sites:', sum(len(v[1]) for v in G.values()))
for src in ['../LPZ-Framegen/source/boot3/main.c', 'gk-lpz/source/boot3/main.c']:
    s = cform(U+src)
    print('\n#####', src, 'sites parsed:', len(s))
    for name, (dflt, sites) in G.items():
        ov = overlaps(s, sites)
        if ov:
            same = sum(1 for x,y in ov if x[3]==y[3] and x[0]==y[0])
            print('  VI[%s] default=%d  overlaps=%d  identical_new_bytes=%d' % (name, dflt, len(ov), same))
            for x,y in ov:
                tag = 'SAME' if (x[0]==y[0] and x[3]==y[3]) else ('DIFF-VALUE' if x[0]==y[0] else 'PARTIAL-OVERLAP')
                print('     %s rva=%#x(len %d) vs vi rva=%#x(len %d)  ours=%s vi=%s' % (tag, x[0],x[1],y[0],y[1], x[3][:24], y[3][:24]))
