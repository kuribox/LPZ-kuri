# Arquitectura de coexistencia con VI-Patch (lpz-unified)

Objetivo: LPZ (framegen) y TODAS las opciones de VI-Patch a la vez, sin que ninguno pise al otro.

## Donde vive cada cosa

| Pieza | Donde | Por que no choca con VI-Patch |
|---|---|---|
| Rutina del 3er buffer (305 B) | final del `.eh_frame` del juego, `+0x000` de la cueva | VI-Patch solo usa `.eh_frame` en SceShellCore (otro proceso). Lo comprueba `tools/check_regions.py` |
| Blob de mihawk (5003 B) | final del `.eh_frame`, `+0x200` | idem; es independiente de posicion (`-fPIE`, base 0) |
| Estado de mihawk (3840 B) | bss RVA `0xDC86000` | pagina libre segun HSgod/gk-lpz; VI-Patch no la usa |
| Estado del 3er buffer (128 B) | bss RVA `0xE7C6F80` | hueco entre VI `0xE7C6F50` y `0xE7C7020` |
| GOT `scePadReadState`, `sceVideoOutSetFlipRate` | slots del juego | VI-Patch solo escribe el slot `sceVideoOutOpen`; sus re-enganches de RB/SetFlipRate estan desactivados |

La cueva es `[eh_end - 0x40 - 0x1800, eh_end - 0x40)` alineada a 16. `boot3` y `mihawk` la calculan igual (`source/shared/ehcave.h`),
leyendo el objeto dynlib del modulo principal (`kproc + 0x3e8`, mapbase `0x400000`). Se pasa a RWX con `kernel_mprotect(…, 7)` sobre las
paginas de 16 KB que la cubren y se deja asi (si se devolviera a R no podria ejecutarse).

Es la misma tecnica que PS Patch System (illusionyy, Apache-2.0) y VI-Patch usan sobre SceShellCore (RWX del modulo + codigo al final del `.eh_frame`).

## Que se pisa del juego
~6 KB de datos de desenrollado (unwind) al final del `.eh_frame`. Solo importan si el juego lanza o depura una excepcion C++ que
pase por esas funciones. No se toca el terminador (`EH_TAIL_KEEP = 0x40`).

## Parches compartidos: VI-Patch manda (sin depender del orden de carga)
`source/shared/vi_guard.h` lee `/data/vi-patch/vipatch.txt`:
- `Weather fix` / `Weather fix Classic` activo -> LPZ no aplica su clima.
- `No Vignette` activo -> LPZ no aplica su vignette.
- `1080p` activo -> LPZ no aplica su resolucion.
- `720p` activo -> LPZ no inyecta (su framegen solo admite 50/60 %).
Sin `vipatch.txt` (VI-Patch no instalado) no se cede nada.

## Orden de carga
Da igual para las memorias (ninguna region compartida). Para los parches de sitio compartido decide `vipatch.txt`, no el orden.

## Comprobaciones automaticas (`tools/build_all.sh`)
1. `tools/check_regions.py`: regiones propias vs. TODO lo que VI-Patch puede escribir + VI-Patch no usa el `.eh_frame` del juego + VI-Patch no reengancha RB/SetFlipRate.
2. `tools/verify_reloc.py`: la aritmetica de reubicacion de la rutina (jmp final y llamada del gancho) para varias bases.
3. La blob se enlaza en dos bases distintas y los binarios tienen que ser identicos (independencia de posicion).

## Sin verificar en consola
- Que `kernel_mprotect(RWX)` deje ejecutar codigo en el `.eh_frame` del **juego** (hay precedente en SceShellCore).
- Que `proc + 0x3e8` sea la lista dynlib en tu firmware para el proceso del juego (si no, LPZ no inyecta y lo dice en el log).
- Que la blob PIE se comporte igual que la original en consola.
