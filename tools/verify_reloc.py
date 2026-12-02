#!/usr/bin/env python3
"""Verifica la aritmetica de reubicacion de boot3 (copia de la logica de main.c) y la desensambla con llvm-objdump."""
import re, subprocess, struct, os, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
h = open(os.path.join(ROOT, 'source/boot3/cave.h')).read()
code = bytearray(int(x) for x in re.search(r'CAVE_CODE\[\d+\] = \{([^}]*)\}', h).group(1).split(','))
d = lambda n: int(re.search(r'#define %s\s+(\S+?)(ULL)?\s' % n, h + '\n').group(1), 0)
REG2, HOOK, JOFF = d('CAVE_REG2'), d('CAVE_HOOK'), d('CAVE_JMP_REL_OFF')
ok = True
for cave in (0x400000 + 0x0DC00000 - 0x1840, 0x7AB0000, 0x13370000 + 0x10):   # varias bases posibles de .eh_frame
    c = bytearray(code)
    jrel = (REG2 - (cave + len(c))) & 0xffffffff
    crel = (cave - (HOOK + 5)) & 0xffffffff
    c[JOFF:JOFF + 4] = struct.pack('<I', jrel)
    call = b'\xe8' + struct.pack('<I', crel)
    # destinos efectivos
    jmp_target = (cave + JOFF + 4 + struct.unpack('<i', struct.pack('<I', jrel))[0]) & 0xffffffffffff
    call_target = (HOOK + 5 + struct.unpack('<i', struct.pack('<I', crel))[0]) & 0xffffffffffff
    good = jmp_target == REG2 and call_target == cave and c[JOFF - 1] == 0xe9
    ok &= good
    print('cueva %#x: jmp final -> %#x (esperado %#x)  call del gancho -> %#x (esperado %#x)  %s' %
          (cave, jmp_target, REG2, call_target, cave, 'OK' if good else 'FALLO'))
# desensamblado de la cola con el cave del primer caso
cave = 0x400000 + 0x0DC00000 - 0x1840
c = bytearray(code); c[JOFF:JOFF + 4] = struct.pack('<I', (REG2 - (cave + len(c))) & 0xffffffff)
sdk = 'C:/Users/Kuri/projects/toolchain/ps5-payload-sdk/win/'
tmp = os.path.join(ROOT, 'build', 't', 'cave.bin'); open(tmp, 'wb').write(c)
out = subprocess.run(['llvm-objdump', '-D', '-b', 'binary', '-m', 'i386:x86-64', '--adjust-vma=%#x' % cave, '--no-show-raw-insn', tmp],
                     capture_output=True, text=True, env=dict(os.environ, PATH=sdk + os.pathsep + os.environ['PATH'])).stdout
print('\n'.join(out.strip().splitlines()[-4:]))
# la rutina no debe tener ningun otro salto/call relativo hacia fuera (si lo tuviera, dejaria de ser reubicable)
ext = [l for l in out.splitlines() if re.search(r'\b(call|jmp|j[a-z]+)\s+0x', l) and not re.search(r'0x%x' % REG2, l)]
inside = [l for l in ext if any(int(m, 16) >= cave and int(m, 16) < cave + len(c) for m in re.findall(r'0x([0-9a-f]+)', l.split('\t')[-1]))]
print('saltos relativos no internos:', len(ext) - len(inside))
sys.exit(0 if ok and len(ext) == len(inside) else 1)
