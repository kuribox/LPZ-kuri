#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
# Escribe en docs/patches/ mi diferencia contra LPZ v1.3.1 (fe2793c), un .patch por archivo escrito a mano.
# Aplicar uno sobre un LPZ nuevo: git apply --3way docs/patches/<archivo>.patch
cd "$(dirname "$0")/.." || exit 1
BASE=${1:-fe2793c}
mkdir -p docs/patches && rm -f docs/patches/*.patch
for f in source/auto/main.c source/boot3/main.c source/boot3/mkcave3.py source/mihawk/blob.c source/mihawk/blob.ld source/mihawk/build.sh \
         source/vg/vg_guard.comp source/mihawk/lsfg_build.h source/mihawk/main.c source/mihawk/menu_draw.h source/mihawk/menu_logic.h source/mihawk/state.h source/mihawk/web_menu.h; do
  git diff "$BASE" HEAD -- "$f" > "docs/patches/$(echo "${f#source/}" | tr / _).patch"
done
ls -la docs/patches
