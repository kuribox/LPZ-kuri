#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
# Compila boot3 en Windows (git-bash). Uso: tools/build_boot3.sh [salida.elf] [-D...]
ROOT="$(cd "$(dirname "$0")/.." && pwd -W 2>/dev/null || pwd)"
SDK="${PS5_PAYLOAD_SDK:-F:/project/ps5-payload-sdk}"
OUT="${1:-build/boot3.elf}"; [ $# -gt 0 ] && shift
SDKM="$(cd "$SDK" 2>/dev/null && pwd)"; export PATH="$SDKM/win:$PATH"
cd "$ROOT/source/boot3" && clang --sysroot="$SDK" -target x86_64-sie-ps5 -isysroot "$SDK" -isystem "$SDK/target/include" \
  -L "$SDK/target/lib" -L "$SDK/target/user/homebrew/lib" -fno-stack-protector -fno-plt -femulated-tls -Wall -O2 "$@" \
  -o "$ROOT/$OUT" main.c -lc -lkernel_web -lSceLibcInternal -lSceNet -lSceNotification
