#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Verifica la cueva de 120 Hz DESENSAMBLANDO de verdad: reubica la plantilla de unlock.h (misma formula que ul_f120_build) a varias
direcciones y comprueba que los 4 accesos rip-relativos caen en UL_SYM_RVA (1) y UL_STATUS_RVA (3), y que ningun salto sale de la cueva."""
import re, struct, subprocess, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SDK = 'F:/project/ps5-payload-sdk/win/'
ENV = dict(os.environ, PATH=SDK + os.pathsep + os.environ['PATH'])
u = open(os.path.join(ROOT, 'source/shared/unlock.h'), encoding='utf8').read()
d = lambda n: int(re.search(r'#define %s\s+(0x[0-9a-fA-F]+)u' % n, u).group(1), 16)
SYM, ST = d('UL_SYM_RVA'), d('UL_STATUS_RVA')
tpl = u.split('ul_f120_template[111] = {')[1].split('};')[0]
code = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', tpl)); assert len(code) == 111, len(code)
BASE = 0x400000; ok = True
for cave_va in (BASE + 0x0DFFE000, BASE + 0x7AB0000, BASE + 0x0A000010):
    cave = cave_va - BASE; out = bytearray(code)
    for off, base_off, tgt in ((10, 14, SYM), (0x48, 0x50, ST), (0x54, 0x59, ST), (0x5d, 0x65, ST)):   # = ul_f120_build
        out[off:off + 4] = struct.pack('<I', (tgt - (cave + base_off)) & 0xffffffff)
    b = os.path.join(ROOT, 'build', 't', 'f120.bin'); o = os.path.join(ROOT, 'build', 't', 'f120.o'); open(b, 'wb').write(out)
    subprocess.run(['llvm-objcopy', '-I', 'binary', '-O', 'elf64-x86-64', '--rename-section', '.data=.text,alloc,load,readonly,code', b, o], check=True, env=ENV)
    asm = subprocess.run(['llvm-objdump', '-d', '-M', 'intel', '--no-show-raw-insn', o], capture_output=True, text=True, env=ENV, check=True).stdout
    rip = [int(m.group(1), 16) for m in re.finditer(r'\[rip [+-] 0x[0-9a-f]+\][^#\n]*#\s*0x([0-9a-f]+)', asm)]
    rip = sorted((cave + n) & 0xffffffffffffffff for n in rip)
    nrip = len(re.findall(r'\[rip', asm))
    br = [int(m.group(2), 16) for m in re.finditer(r'\b(call|jmp|j[a-z]+)\s+0x([0-9a-f]+)', asm) if m.group(1) != 'call']
    out_br = [x for x in br if not (0 <= x < len(code))]
    got = sorted(set(rip)); want = sorted({SYM, ST})
    good = nrip == 4 and got == want and not out_br
    ok &= good
    print('cueva %#x: accesos rip=%d destinos=%s (esperado %s) saltos externos=%d  %s' % (cave_va, nrip, [hex(x) for x in got], [hex(x) for x in want], len(out_br), 'OK' if good else 'FALLO'))
sys.exit(0 if ok else 1)
