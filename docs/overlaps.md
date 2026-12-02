# Fase 1 - solapamientos (RVAs, GTA VI PPSA38500 01.002.001)
Upstreams en `upstream/` (clones --depth 1, no versionados). Script: `tools/overlap.py` (solo sitios con bytes literales; los calculados por macro no se parsean).
Commits analizados: LPZ fe2793c (v1.3.1), VI-Patch a65de04, gk-lpz 8045773, HSgod 95f0791.

| # | Conflicto | Tipo | Gravedad |
|---|-----------|------|----------|
| 1 | sceVideoOutOpen GOT 0xA3EAA00: VI "120 Hz" (default ON, cave 0x8F6BE00) vs gk-lpz/HSgod force120 (cave 0x8F69500). Cada uno hace fallback a 60 Hz si el slot ya esta tomado | hook GOT | ALTA |
| 2 | Cave gk force120 0x8F69500+111 cae dentro de VI "Unlock hidden settings" (default ON): 0x8F69400+331 y 0x8F6954C+49 | memoria | ALTA |
| 3 | Cave 3er buffer LPZ/gk 0x8F6BC00 vs VI Gyro aim 0x8F6BC00+450 (default OFF); posible solape con VI 120Hz 0x8F6BE00 si la cave LPZ >0x200 (tamano por verificar) | memoria | MEDIA |
| 4 | 60 FPS: VI y gk-lpz escriben los mismos sitios 0x3F73E51 / 0x40D2BE1 (VI=0x3c) ; 0x41EC831 identico | valor | MEDIA (cede uno) |
| 5 | Resolucion 0x62EADC0: VI 1080p/720p (21B) vs LPZ/gk res fix (18B); LPZ ademas RESTAURA si otro parche cambia | valor + vigilancia | ALTA si VI 1080p ON |
| 6 | No Vignette: LPZ jmp 6B en 0xA722AF vs VI 1B en 0xA722B0 (VI reconoce la forma LPZ) | parcial | BAJA |
| 7 | Weather "Classic" y Skip logos: bytes IDENTICOS en ambos | idempotente | NINGUNA |
| 8 | Weather fix v3 de VI (default ON, cave 0x8F6A400 + hook 0x151BF25) vs weather Classic de LPZ (0x14E74xx): sitios distintos, pero ambos activos = doble logica | semantico | A VERIFICAR |
| 9 | LPZ asume 60 Hz de salida y avisa si hay 120 Hz (issue #42); VI 120 Hz es default ON | semantico | ALTA -> motor FG debe usar cadencia 1:1 de gk-lpz |
| 10 | Estado LPZ/gk en 0xE7C6F80+0x80: sin solape con VI (LPZ ya lo movio por VI Patch, PR #12/#25) | ok | NINGUNA |

## Actualizacion (fase 2) - mapa completo y estado de cada conflicto
Mapa reservado de VI-Patch = tablas `patches.h` + cuevas fuera de tabla (radio 591 B @0x8F6B9A0, icon hook 312 B @0x8F6AE70,
capture 179 B @0x8F6B600, blank 20 B @0x8F6AFE0) + bss 0xE7C6000-0xE7C8000 + GOT 0xA3EAA00/28/B8. `tools/check_regions.py` lo calcula
y compara con nuestras regiones (exit 1 si hay solape). VI-Patch DESACTIVA su funcion si su cueva no esta libre, asi que invadirla la apaga sin aviso.

| Region propia | Estado |
|---|---|
| mihawk estado (3840 B) | RESUELTO: movido 0xE7C7000 -> 0xDC86000 (`state.h`). Compila. |
| 3er buffer estado (0x80 B @0xE7C6F80) | ok (hueco entre VI 0xE7C6F50 y 0xE7C7020) |
| mihawk blob (5003 B, codigo) | PENDIENTE: no cabe. Con TODAS las opciones de VI el mayor hueco libre contiguo es <622 B y lo ocupa la cueva de radio |
| 3er buffer cave (305 B, codigo) | PENDIENTE: 0x8F6BC00 choca con Gyro aim (opcional) |
| 120 Hz (GOT 0xA3EAA00) | PENDIENTE: gk-lpz y VI enganchan el mismo slot |

Bloqueo tecnico: no hay hueco de codigo estatico libre. Unica salida conflict-free = codigo en memoria dinamica (el juego asigna) o en una pagina
bss con mprotect RWX; que el kernel permita ejecutar ahi NO esta verificado y requiere consola. El SDK solo trae copyin/copyout/mprotect (sin mmap remoto).
