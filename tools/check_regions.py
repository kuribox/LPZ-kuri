#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Gate de conflictos: ninguna region propia (estado, GOT) puede tocar nada de VI-Patch, y VI-Patch no puede usar el
.eh_frame del juego (donde vive nuestro codigo). Fuente de verdad = ref/VI-Patch/src. Se vuelve a ejecutar con cada release
nueva (`tools/fetch_refs.sh` y luego este script). Sale con codigo 1 si hay solape. Todo en RVA del eboot (base 0x400000).

Reservado de VI-Patch = TODAS las opciones, activas o no: el usuario puede activarlas cuando quiera, y VI-Patch desactiva
su propia funcion si encuentra su cueva ocupada ("cave area not free: off"), asi que invadirla apaga un parche suyo en silencio.

Codigo propio (rutina del 3er buffer + blob de mihawk, ~5.3 KB): NO esta en la lista de abajo porque vive en el FINAL del
.eh_frame del juego (shared/ehcave.h, direccion calculada en ejecucion). Que eso sea seguro lo comprueba check_eh_unused().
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
    def L(h, name):
        m = re.search(r'#define %s\s+(\d+)' % name, read(h)); return int(m.group(1)) if m else None
    res += [(0x8F6B9A0, 0x8F6B9A0 + (L('ri_cave.h', 'RI_CAVE_LEN') or 591), 'VI[radio cave]'),
            (0x8F6AE70, 0x8F6AE70 + (L('ri_iconhook.h', 'RI_ICONHOOK_LEN') or 312), 'VI[radio icon hook]'),
            (0x8F6B600, 0x8F6B600 + 179, 'VI[radio capture cave]'),
            (0x8F6AFE0, 0x8F6AFE0 + 20, 'VI[radio blank]')]
    # bss: VI usa casi todo el par de paginas libres; se reserva entero salvo la ventana que sabemos libre
    res += [(0xE7C6000, 0xE7C6F80, 'VI[bss pagina 0xE7C6000]'), (0xE7C7000, 0xE7C8000, 'VI[bss pagina 0xE7C7000]')]
    # GOT: VI solo ESCRIBE el slot sceVideoOutOpen. Los re-enganches de RegisterBuffers2/SetFlipRate estan desactivados
    # en su codigo (`for (i = 0; i < 0; ...)`); lo comprueba check_got_hooks().
    res.append((0xA3EAA00, 0xA3EAA08, 'VI[GOT sceVideoOutOpen]'))
    return res

# --- regiones propias estaticas ---------------------------------------------------------------------------------
OURS = [
    ('mihawk estado',               0xDC86000, 0xF00, 'pagina libre segun HSgod/gk-lpz (era 0xE7C7000, de VI-Patch)'),
    ('3er buffer estado',           0xE7C6F80, 0x80,  'hueco entre VI 0xE7C6F50 y 0xE7C7020'),
    ('120 Hz status (cola pag. bss)',0xDC86F00, 4,   'pegado al final del estado de mihawk (0xDC86000+0xF00); VI no lo usa'),
    ('120 Hz simbolos (RELRO)',    0xA3EDA00, 24,    'zona libre de RELRO, como HSgod; VI no la usa'),
    ('GOT scePadReadState',         0xA3EA780, 8,     'LPZ lo engancha; VI no'),
    ('GOT sceVideoOutSetFlipRate',  0xA3EAAB8, 8,     'LPZ lo engancha; VI solo lo LEE (re-enganche desactivado)'),
]

def check_eh_unused():
    """VI-Patch solo debe tocar .eh_frame dentro de su port de ShellCore HFR (otro proceso), nunca el del juego."""
    c = read('vipatch.c')
    a = c.index('ShellCore HFR'); b = c.index('static void hfr_shellcore'); e = c.index('\n}\n', b)
    outside = [m.start() for m in re.finditer(r'eh_frame', c) if not (a <= m.start() <= e)]
    others = [f for f in os.listdir(VI) if f.endswith(('.c', '.h')) and f != 'vipatch.c' and 'eh_frame' in read(f)]
    return (not outside and not others), outside, others

def check_got_hooks():
    """El bucle que reengancha RegisterBuffers2/SetFlipRate tiene que seguir desactivado (i < 0)."""
    c = read('vipatch.c')
    return bool(re.search(r'for \(int i = 0; i < 0; i\+\+\)\s*\{\s*/\* re-apply hooks OFF', c))

def check_domains():
    """El codigo propio solo engancha sceVideoOutOpen / escribe el limite de FPS si VI-Patch no manda en ese dominio."""
    b = open(os.path.join(ROOT, 'source', 'boot3', 'main.c'), encoding='utf8', errors='ignore').read()
    ok120 = 'else if (ul_vi_owns_120())' in b and b.count('ul_f120_negotiate(') == 1 and b.index('ul_f120_negotiate(') > b.index('else if (ul_vi_owns_120())')
    okfps = 'else if (ul_vi_owns_fps())' in b and b.count('ul_apply_cap(') == 1 and b.index('g_ul_fps_ours = ul_preflight') > b.index('else if (ul_vi_owns_fps())')
    return ok120, okfps

def main():
    res = sorted(vi_reserved()); fail = 0
    for name, a, n, why in OURS:
        hits = sorted({lbl for s, e, lbl in res if s < a + n and a < e})
        st = 'FALLO' if hits else 'ok'; fail += bool(hits)
        print('%-28s [%#x,%#x) %-6s %s' % (name, a, a + n, st, ', '.join(hits) or why))
    ok, outside, others = check_eh_unused()
    print('%-28s %s' % ('.eh_frame del juego', 'ok     VI-Patch solo lo usa en SceShellCore (otro proceso)' if ok else
                        'FALLO  VI-Patch usa eh_frame fuera de su port de ShellCore: %s %s' % (outside, others)))
    fail += (not ok)
    g = check_got_hooks()
    print('%-28s %s' % ('GOT re-enganches de VI', 'ok     desactivados en VI-Patch' if g else
                        'FALLO  VI-Patch volvio a enganchar RegisterBuffers2/SetFlipRate: revisar'))
    fail += (not g)
    o120, ofps = check_domains()
    print('%-28s %s' % ('dominio 120 Hz (GOT Open)', 'ok     solo se engancha si VI-Patch no tiene "120 Hz"' if o120 else 'FALLO  la negociacion 120 Hz no esta condicionada a VI-Patch'))
    print('%-28s %s' % ('dominio limite de FPS', 'ok     solo se escribe si VI-Patch no tiene "60/40 FPS"' if ofps else 'FALLO  el limite de FPS no esta condicionado a VI-Patch'))
    fail += (not o120) + (not ofps)
    print('\nreservado VI-Patch (todas las opciones): %d rangos' % len(res))
    return 1 if fail else 0

if __name__ == '__main__':
    sys.exit(main())
