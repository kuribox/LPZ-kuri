#!/usr/bin/env python3
"""Gate de conflictos: ninguna region propia (codigo, estado, GOT, sitios de parche) puede tocar nada de VI-Patch.

Fuente de verdad = ref/VI-Patch/src (patches.h + vipatch.c + ri_*.h). Se vuelve a ejecutar con cada release nueva
(`tools/fetch_refs.sh` y luego este script). Sale con codigo 1 si hay solape. Todo en RVA del eboot (base 0x400000).

Reservado de VI-Patch = TODAS las opciones, activas o no: el usuario puede activarlas cuando quiera, y VI-Patch desactiva
su propia funcion si encuentra la zona ocupada ("cave area not free: off"), asi que invadirla apaga un parche suyo en silencio.
"""
import re, sys, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VI = os.path.join(ROOT, 'ref', 'VI-Patch', 'src')

def read(name):
    return open(os.path.join(VI, name), encoding='utf8', errors='ignore').read()

def vi_reserved():
    """-> list of (start, end, label)"""
    t = read('patches.h'); res = []
    arrs = {}
    for m in re.finditer(r'static const struct pline (\w+)\[\]\s*=\s*\{(.*?)\n\};', t, re.S):
        arrs[m.group(1)] = [(int(s.group(1), 16), int(s.group(2))) for s in
                            re.finditer(r'\{\s*(0x[0-9a-fA-F]+),\s*(\d+),', m.group(2))]
    for m in re.finditer(r'\{"([^"]+)",\s*\d,\s*[^,]+,\s*(\w+)\}', t.split('GROUPS[]')[1]):
        for rva, n in arrs.get(m.group(2), []):
            res.append((rva, rva + n, 'VI[%s]' % m.group(1)))
    # cuevas escritas desde codigo C (fuera de las tablas)
    c = read('vipatch.c')
    def L(h, name):
        m = re.search(r'#define %s\s+(\d+)' % name, read(h)); return int(m.group(1)) if m else None
    res += [(0x8F6B9A0, 0x8F6B9A0 + (L('ri_cave.h', 'RI_CAVE_LEN') or 591), 'VI[radio cave]'),
            (0x8F6AE70, 0x8F6AE70 + (L('ri_iconhook.h', 'RI_ICONHOOK_LEN') or 312), 'VI[radio icon hook]'),
            (0x8F6B600, 0x8F6B600 + 179, 'VI[radio capture cave]'),
            (0x8F6AFE0, 0x8F6AFE0 + 20, 'VI[radio blank]')]
    # bss: VI usa casi todo el par de paginas libres; se reserva entero salvo la ventana que sabemos libre
    res += [(0xE7C6000, 0xE7C6F80, 'VI[bss pagina 0xE7C6000]'), (0xE7C7000, 0xE7C8000, 'VI[bss pagina 0xE7C7000]')]
    # slots GOT que VI engancha
    for rva, nm in ((0xA3EAA00, 'sceVideoOutOpen'), (0xA3EAA28, 'RegisterBuffers2'), (0xA3EAAB8, 'SetFlipRate')):
        res.append((rva, rva + 8, 'VI[GOT %s]' % nm))
    return res

# --- regiones propias (ver FINDINGS) -----------------------------------------------------------------------------
# (nombre, inicio, tamano, tolerado_si_VI_chain): tolerado = comparte el slot GOT encadenando el valor previo
OURS = [
    ('mihawk blob (codigo)',        0x8F6A600, 5003, False),
    ('mihawk estado',               0xDC86000, 0xF00, False),     # movido de 0xE7C7000 (VI lo usa); pagina libre segun HSgod/gk-lpz
    ('3er buffer cave (codigo)',    0x8F6BC00, 305,  False),
    ('3er buffer estado',           0xE7C6F80, 0x80, False),
]

def main():
    res = sorted(vi_reserved())
    bad = 0
    for name, a, n, _ in OURS:
        hits = sorted({lbl for s, e, lbl in res if s < a + n and a < e})
        flag = 'CONFLICTO' if hits else 'ok'
        bad += bool(hits)
        print('%-28s [%#x,%#x) %-9s %s' % (name, a, a + n, flag, ', '.join(hits)))
    print('\nreservado VI-Patch (todas las opciones): %d rangos' % len(res))
    return 1 if bad else 0

if __name__ == '__main__':
    sys.exit(main())
