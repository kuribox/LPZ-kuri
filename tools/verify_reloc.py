#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Verifica la reubicacion de la rutina del 3er buffer (boot3) DESENSAMBLANDO de verdad (bytes -> objeto ELF -> llvm-objdump -d).
Desde LPZ v1.3.3 (0037) la rutina ya no termina en un jmp a RegisterBuffers2: lo llama (movabs rax, REG2; call rax) y vuelve con ret.
 1) la llamada del gancho (formula de boot3/main.c) cae en la cueva, sea cual sea la direccion de la cueva;
 2) la rutina no tiene ningun salto/call relativo hacia fuera de si misma (todo lo externo es movabs + call rax: reubicable);
 3) termina en ret y llama a RegisterBuffers2 por direccion absoluta."""
import re, subprocess, struct, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SDK = 'F:/project/ps5-payload-sdk/win/'
ENV = dict(os.environ, PATH=SDK + os.pathsep + os.environ['PATH'])
os.makedirs(os.path.join(ROOT, 'build', 't'), exist_ok=True)
def disasm(code, name):
    b = os.path.join(ROOT, 'build', 't', name + '.bin'); o = os.path.join(ROOT, 'build', 't', name + '.o')
    open(b, 'wb').write(code)
    subprocess.run(['llvm-objcopy', '-I', 'binary', '-O', 'elf64-x86-64', '--rename-section', '.data=.text,alloc,load,readonly,code', b, o], check=True, env=ENV)
    r = subprocess.run(['llvm-objdump', '-d', '-M', 'intel', '--no-show-raw-insn', o], capture_output=True, text=True, env=ENV, check=True).stdout
    rows = []
    for l in r.splitlines():
        m = re.match(r'\s*([0-9a-f]+):\s*\t(.*)$', l)
        if m: rows.append((int(m.group(1), 16), m.group(2)))
    return rows

h = open(os.path.join(ROOT, 'source/boot3/cave.h')).read()
code = bytearray(int(x) for x in re.search(r'CAVE_CODE\[\d+\] = \{([^}]*)\}', h).group(1).split(','))
HOOK = int(re.search(r'#define CAVE_HOOK\s+(\S+?)(ULL)?\s', h + '\n').group(1), 0)
REG2 = 0x400000 + 0x8f678e0   # RegisterBuffers2 (mkcave3.py)
ok = True
rows = disasm(bytes(code), 'cave3')
for cave in (0x400000 + 0x0DFFE000, 0x7AB0000, 0x13370010):
    call = b'\xe8' + struct.pack('<I', (cave - (HOOK + 5)) & 0xffffffff)
    call_target = (HOOK + 5 + struct.unpack('<i', call[1:])[0]) & ((1 << 64) - 1)
    good = call_target == cave
    ok &= good
    print('cueva %#x: call del gancho -> %#x  %s' % (cave, call_target, 'OK' if good else 'FALLO'))
branch_out = []
for a, t in rows:
    m = re.match(r'(call|jmp|j[a-z]+)\s+0x([0-9a-f]+)', t)
    if m and not (0 <= int(m.group(2), 16) < len(code)): branch_out.append((hex(a), t))
print('saltos relativos externos:', len(branch_out), branch_out[:3])
ok &= not branch_out
ok &= rows[-1][1].strip().startswith('ret')
has_reg2 = any(hex(REG2) in t for a, t in rows)
ok &= has_reg2
print('ultima instruccion:', rows[-1][1].strip(), '| movabs REG2 presente:', has_reg2)
print('instrucciones desensambladas:', len(rows))
sys.exit(0 if ok and len(rows) > 50 else 1)
