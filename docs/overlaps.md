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
