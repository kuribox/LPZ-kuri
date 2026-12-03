#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
"""Verifica la reubicacion de la rutina del 3er buffer (boot3) DESENSAMBLANDO de verdad (bytes -> objeto ELF -> llvm-objdump -d):
 1) con la direccion de cueva que sea, el jmp final cae en RegisterBuffers2 y la llamada del gancho cae en la cueva;
 2) la rutina no tiene ningun otro salto/call relativo hacia fuera de si misma (si lo tuviera dejaria de ser reubicable)."""
import re, subprocess, struct, os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SDK = 'F:/project/ps5-payload-sdk/win/'
ENV = dict(os.environ, PATH=SDK + os.pathsep + os.environ['PATH'])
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
d = lambda n: int(re.search(r'#define %s\s+(\S+?)(ULL)?\s' % n, h + '\n').group(1), 0)
REG2, HOOK, JOFF = d('CAVE_REG2'), d('CAVE_HOOK'), d('CAVE_JMP_REL_OFF')
ok = True
for cave in (0x400000 + 0x0DFFE000, 0x7AB0000, 0x13370010):
    c = bytearray(code)
    c[JOFF:JOFF + 4] = struct.pack('<I', (REG2 - (cave + len(c))) & 0xffffffff)      # misma formula que boot3/main.c
    call = b'\xe8' + struct.pack('<I', (cave - (HOOK + 5)) & 0xffffffff)
    rows = disasm(bytes(c), 'cave3')
    tail = [t for a, t in rows if a == JOFF - 1][0]                                 # el opcode e9 esta justo antes del rel32
    jt = int(re.search(r'jmp\s+0x([0-9a-f]+)', tail).group(1), 16)                  # destino relativo al inicio de la rutina
    call_target = (HOOK + 5 + struct.unpack('<i', call[1:])[0])
    branch_out = []
    for a, t in rows:
        m = re.match(r'(call|jmp|j[a-z]+)\s+0x([0-9a-f]+)', t)
        if m and a != JOFF - 1 and not (0 <= int(m.group(2), 16) < len(c)): branch_out.append((hex(a), t))
    M = (1 << 64) - 1
    good = ((cave + jt) & M == REG2) and call_target == cave and not branch_out
    ok &= good
    print('cueva %#x: jmp final -> %#x (esperado %#x), call del gancho -> %#x, saltos relativos externos: %d  %s' %
          (cave, (cave + jt) & M, REG2, call_target, len(branch_out), 'OK' if good else 'FALLO'))
print('instrucciones desensambladas:', len(rows))
sys.exit(0 if ok and len(rows) > 50 else 1)
