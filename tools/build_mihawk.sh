#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
# Compila blob + inyector mihawk en Windows (git-bash). Salidas en build/. Uso: tools/build_mihawk.sh [-DFLAG ...]
ROOT="$(cd "$(dirname "$0")/.." && pwd -W 2>/dev/null || pwd)"
SDK="${PS5_PAYLOAD_SDK:-F:/project/ps5-payload-sdk}"
SDKM="$(cd "$SDK" 2>/dev/null && pwd)"; export PATH="$SDKM/win:$PATH"
set -e; cd "$ROOT/source/mihawk"
python -I mkpipe.py
python -I -c "b=open('../menu/font.bin','rb').read();open('font_bin.h','w',newline='').write('#define FONT_LEN %d\n#define FONT_LEN2 0\nstatic const unsigned char FONT[%d] = {%s};\n'%(len(b),len(b),','.join(str(x) for x in b)))" 2>/dev/null || true
clang -target x86_64-unknown-none -ffreestanding -fPIE -mno-red-zone -fno-stack-protector -fno-builtin -mgeneral-regs-only -fno-jump-tables -O2 -Wall -c blob.c -o blob.o
ld.lld -T blob.ld -o blob.elf blob.o
llvm-objcopy -O binary blob.elf blob.bin
llvm-nm blob.elf | awk '$3=="mh_pad"{print "#define BLOB_PAD_OFF (0x" $1 ")"} $3=="mh_rate"{print "#define BLOB_RATE_OFF (0x" $1 ")"}' > blob_off.h
python -I -c "b=open('blob.bin','rb').read();print('blob bytes',len(b));assert len(b)<=0x1600,len(b);open('blob_bin.h','w',newline='\n').write('static const unsigned char BLOB[%d] = {%s};\n'%(len(b),','.join(str(x) for x in b)))"
for M in 2; do
clang --sysroot="$SDK" -target x86_64-sie-ps5 -isysroot "$SDK" -isystem "$SDK/target/include" -L "$SDK/target/lib" -L "$SDK/target/user/homebrew/lib" -fno-stack-protector -fno-plt -femulated-tls -Wall -O2 -DNO_LSFG -DAUTO "$@" -DMODE=$M -o "$ROOT/build/mihawk_m$M.elf" main.c weights.c -lc -lkernel_web -lSceLibcInternal -lSceNet -lSceNotification
done
ls -la "$ROOT"/build/mihawk_m*.elf
