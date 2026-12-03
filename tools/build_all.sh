#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
# Build completo y verificado: gate de conflictos -> boot3 -> mihawk -> lanzador (un solo ELF). Salida: build/Kuri-LPZ.elf
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd -W 2>/dev/null || pwd)"
SDK="${PS5_PAYLOAD_SDK:-F:/project/ps5-payload-sdk}"
SDKM="$(cd "$SDK" && pwd)"; export PATH="$SDKM/win:$PATH"
cd "$ROOT"
python tools/gen_vi_guard.py
python tools/check_regions.py            # exit 1 si algo nuestro pisa un parche de VI-Patch o VI-Patch toca el .eh_frame del juego
python tools/check_fx.py                # fx_k.h (filtro de imagen): ABI y cargas de descriptores como espera el injector
python tools/embed_web.py                # web_page.html -> web_html.h
python tools/check_web_page.py           # el JS de la pagina web compila y sus botones funcionan
python tools/check_shared_sites.py       # los sitios que escriben LPZ y VI-Patch a la vez tienen que llevar los mismos bytes
python tools/verify_reloc.py             # aritmetica de reubicacion de la rutina del 3er buffer
python tools/verify_f120.py              # idem para la cueva de negociacion 120 Hz (rip-relativos a status/simbolos)
sh tools/build_boot3.sh build/boot3.elf
sh tools/build_mihawk.sh
cd source/auto && clang --sysroot="$SDK" -target x86_64-sie-ps5 -isysroot "$SDK" -isystem "$SDK/target/include" -L "$SDK/target/lib" \
  -L "$SDK/target/user/homebrew/lib" -fno-stack-protector -fno-plt -femulated-tls -Wall -O2 -DAUTO -DNO_LSFG \
  "-DBOOT3_ELF=$ROOT/build/boot3.elf" "-DMIHAWK_ELF=$ROOT/build/mihawk_m2.elf" \
  -o "$ROOT/build/Kuri-LPZ.elf" main.c -lc -lkernel_web -lSceLibcInternal -lSceNet -lSceNotification
ls -la "$ROOT/build/Kuri-LPZ.elf"; sha256sum "$ROOT/build/Kuri-LPZ.elf"
