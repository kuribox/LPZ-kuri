# Kuri - LPZ: guia de portado (reaplicar mis cambios sobre LPZ / VI-Patch nuevos)

Para quien mantiene este fork. Dice **que se cambio, en que archivos, como reconocerlo en el codigo y como rehacerlo** cuando
cambien LPZ Framegen (Lilpez), VI-Patch (ZiZc3), gk-lpz o el FPS Unlocker de HSgod.

- Base: `Lilpez/LPZ-Framegen` @ `fe2793c` (v1.3.1). Este repo **comparte historial** con ese commit: `git merge upstream/main` funciona.
- Todo cambio propio en archivos de LPZ lleva el marcador `[unified]` en un comentario (`grep -rn "\[unified\]" source`).
- Los archivos nuevos (no existen en LPZ) no llevan marcador: estan listados en la seccion 2.

## 1. Flujo para actualizar

### 1.1 LPZ original trae cambios
```sh
git remote add upstream https://github.com/Lilpez/LPZ-Framegen.git   # una vez
git fetch upstream
git checkout -b porting-lpz-X.Y && git merge upstream/main
```
1. Resolver conflictos con la seccion 3 (cada cambio dice en que funcion vive). Los marcadores `[unified]` muestran lo mio.
2. **Archivos generados: no se mergean a mano, se regeneran** (ver 2.3): `pipe.h`, `blob*`, `font_bin.h`, `web_html.h`, `vi_guard_gen.h`, `fx_k.h`, `overlay2_k.h`. Ante conflicto en ellos, quedarse con cualquier lado y regenerar.
3. Si LPZ cambio **offsets o direcciones del juego** (RVAs del 3er buffer, `REG2`, `HOOK`, estado `0xE7C6F80`), mirar 3.1 y repetir `tools/check_regions.py`.
4. `sh tools/build_all.sh` tiene que terminar con exit 0 (hace todos los chequeos). Si el blob supera `0x1600` bytes la build falla: recortar en `blob.c`.
5. Probar en consola (nada de lo de abajo esta verificado en hardware salvo lo que digan los logs de `/data/lpz/*.txt`).

Parches por archivo, para ver o aplicar mi diferencia exacta contra LPZ v1.3.1 sin tocar git: `sh tools/make_patches.sh` los escribe en `docs/patches/` (`git apply --3way docs/patches/<archivo>.patch`). Ya hay una copia generada en el repo.

### 1.2 VI-Patch cambia
VI-Patch no se incluye. Se usa de tres formas, cada una con su paso:
1. **Mapa de regiones** (`tools/check_regions.py`): lee `ref/VI-Patch` (`tools/fetch_refs.sh` lo clona/actualiza). Correr `sh tools/build_all.sh`; si falla por solape, mover **mi** region (cueva, estado) a un hueco libre. Mis regiones: cueva `.eh_frame` fin-`0x40`-`0x1800`, estado mihawk `0xDC86000`, estado 3er buffer `0xE7C6F80`, status 120 Hz `0xDC86F00`, simbolos `0xA3EDA00`.
2. **Nombres de opciones** (`source/shared/vi_guard.h`, generado por `tools/gen_vi_guard.py` -> `vi_guard_gen.h`): si VI-Patch renombra una opcion (`60 FPS`, `40 FPS`, `120 Hz`, `1080p`, `720p`), actualizar `vi_on("...")` en `unlock.h`, `main.c` y `boot3/main.c` (buscar `vi_on(`).
3. **Sitios compartidos** (`tools/check_shared_sites.py`): si VI-Patch cambia los bytes de un sitio que yo tambien escribo (limite de FPS `0x3F73E51`, `0x40D2BE1`, `0x41EC831`, divisores flip-rate), igualar los bytes o ceder el dominio (regla: *VI-Patch manda*).
- Clima y vignette **ya no son mios**: si VI-Patch los cambia, no hay nada que portar.

### 1.3 HSgod / gk-lpz cambian
- **Sombras/reflejos/volumetricos bajos** (`boot3/main.c`: `SH_FIX`, `RF_FIX`, `VOL_FIX`): comparar con `ref/ps5-fpsunlocker-gta6/src/gtavi-unlockfps.c` (`low_shadows`, `low_reflections`, `low_volumetric`, buscar `LOW_*_RVA`/`*_CTX`). Si HSgod cambia RVA o bytes, copiarlos.
- **Desbloqueo de FPS y 120 Hz** (`source/shared/unlock.h`): viene de gk-lpz/HSgod. Comparar sitios del limite (`g_ul_cap`), divisores (`UL_DIV`), la plantilla `ul_f120_template` (111 B) y `ul_f120_negotiate`.

## 2. Mapa de archivos

### 2.1 Archivos de LPZ que modifique (hacer merge manual si hay conflicto)
| Archivo | Que contiene mio |
|---|---|
| `source/auto/main.c` | launcher: espera del juego, relevo en caliente, interruptor general, Reload, avisos al klog, sin aviso de versiones (3.8, 3.9, 3.11, 3.12) |
| `source/boot3/main.c` | cueva `.eh_frame`, VI-Patch manda, desbloqueo, resolucion Off, graficos bajos, sin clima/vignette, `find_game` (3.1, 3.5, 3.9) |
| `source/boot3/cave.h`, `mkcave3.py` | rutina del 3er buffer reubicable (`CAVE_REG2`, `CAVE_JMP_REL_OFF`, sin `CAVE_ADDR`/`CAVE_CALL`) (3.1) |
| `source/mihawk/blob.c`, `blob.ld`, `build.sh` | blob PIE base 0 (`-fPIE`), control 60 Hz + unlock (3.1, 3.4) |
| `source/mihawk/state.h` | estado en `0xDC86000`, campos `unlock60`, `u60_*` al final (3.1, 3.4) |
| `source/mihawk/main.c` | injector: cueva, VI-Patch, unlock, filtro, contador, suspensiones, log (3.1 a 3.7) |
| `source/mihawk/lsfg_build.h` | filtro (`fx_emit`), contador movido (`g_ovmove`) (3.6, 3.7) |
| `source/mihawk/menu_logic.h` | opciones, presets, filtro, graficos, pestanas L1/R1, pestana VI-Patch (3.2, 3.3, 3.5, 3.6, 3.10) |
| `source/vg/vg_guard.comp` | cola de la conferencia general (mezcla gradual); `mihawk/guard_k.h` se regenera con `tools/fx/build_guard.mjs` |
| `source/mihawk/menu_draw.h` | tema naranja, pestanas, toggles (3.3) |
| `source/mihawk/web_menu.h`, `web_page.html` | servidor web de hasta 5 conexiones y pagina propia (3.3) |
| `payloads.json`, `README.md` | nombre/URL del release |

### 2.2 Archivos nuevos (no existen en LPZ)
`source/shared/{ehcave,unlock,vi_guard,vi_guard_gen,payload_off,vipatch_cfg}.h`, `source/fx/fx.comp`, `source/mihawk/{overlay2.comp,overlay2_k.h,fx_k.h,web_page.html,web_html.h}`, `tools/*` (checks, builds, `fx/`), `docs/*`, `UPSTREAM.md`, `.gitattributes`.

### 2.3 Archivos generados (regenerar, no editar)
| Archivo | Como se regenera |
|---|---|
| `source/mihawk/pipe.h` | `tools/build_mihawk.sh` (`mkpipe.py`) |
| `blob.o/.elf/.bin`, `blob_bin.h`, `blob_off.h` | `tools/build_mihawk.sh` (blob a base 0; el limite es 0x1600 B) |
| `font_bin.h` | `tools/build_mihawk.sh` |
| `web_html.h` | `python tools/embed_web.py` (desde `web_page.html`, tope 15000 B) |
| `source/shared/vi_guard_gen.h` | `python tools/gen_vi_guard.py` (lee `ref/VI-Patch`) |
| `source/mihawk/fx_k.h`, `overlay2_k.h` | `cd tools/fx && npm i @webgpu/glslang && node build_fx.mjs && node build_ov.mjs` (necesita `builder/lpz_psbc.js` de LPZ) |
| `source/boot3/cave.h` | `python source/boot3/mkcave3.py` |

## 3. Los cambios, uno por uno

### 3.1 El codigo vive en el `.eh_frame` del juego (coexistencia con VI-Patch)
- **Que**: ni la rutina del 3er buffer (cueva de boot3) ni el blob de mihawk usan las cuevas de `.text`/bss que usa VI-Patch. Van al final del `.eh_frame` del juego (hecho RWX en ejecucion). El estado de mihawk pasa de `0xE7C7000` a `0xDC86000`.
- **Donde**: `source/shared/ehcave.h` (calculo de la cueva: `eh_cave_base`, `eh_write`), `boot3/main.c` (`eh_cave_base(pid, g_log)`, montaje de la rutina con la direccion real), `mihawk/main.c` (`eh_write(pid, MH_BLOB_ADDR, BLOB, ...)` sin devolver proteccion), `state.h` (direccion), `blob.ld` (`. = 0`), `build.sh` (`-fPIE`), `mkcave3.py`/`cave.h`.
- **Rehacer**: (1) crear `ehcave.h`; (2) en boot3 y en mihawk sustituir las direcciones fijas (`CAVE_ADDR`, `MH_BLOB_ADDR`) por `eh_cave_base()+offset` (3er buffer `+0x000`, blob `+0x200`, cueva 120 Hz `+0x1800`); (3) blob a base 0 y PIE; (4) la rutina del 3er buffer calcula en ejecucion el `jmp REG2` final y la llamada del gancho (`CAVE_JMP_REL_OFF`); (5) correr `tools/check_regions.py` y `tools/verify_reloc.py`.
- **Si LPZ cambia el blob o la rutina**: mantener estas reglas: sin direcciones absolutas dentro del blob (`-fPIE`, acceder al estado por puntero), `mh_pad`/`mh_rate` offsets los genera `build.sh` en `blob_off.h`.

### 3.2 VI-Patch manda por dominio (`vi_guard.h`)
- **Que**: lee `/data/vi-patch/vipatch.txt`; si una opcion de VI-Patch esta activa, Kuri-LPZ no toca ese dominio. `vi_hard_conflict()` hace que no se toque nada si una opcion de VI-Patch pisaria mi codigo.
- **Donde**: `shared/vi_guard.h` + `vi_guard_gen.h` (lista generada), llamadas `vi_on(...)`/`vi_hard_conflict()` en `boot3/main.c`, `mihawk/main.c` (`res_mine`, enforce de resolucion), `unlock.h` (`ul_vi_owns_fps/120/cap60`).
- **Rehacer**: crear `vi_guard.h`, y en cada sitio que antes escribia algo de un dominio compartido (resolucion, limite FPS, 120 Hz) envolverlo con la condicion `!vi_on("...")`. Sin `vipatch.txt` no se cede nada.

### 3.3 Interfaz: web, menu del juego, pestanas, presets
- **Web**: la pagina esta en `mihawk/web_page.html`; `tools/embed_web.py` la convierte en `web_html.h`; `web_menu.h` hace `#include "web_html.h"` y atiende hasta 5 conexiones por vuelta (`for (more < 4)`). Pestanas Main/Settings/Filter/Color, barra de progreso, timeout 5 s, indicador Live/Reconnecting/Offline, fila Reload, aviso rojo de fallos. Sin "Report a problem". `tools/check_web_page.py` ejecuta los onclick generados.
- **Menu del juego**: `menu_draw.h` (tema naranja `C_ACC`, `md_toggle`/`md_chevron`, `struct md_view.page`, cabecera `MD_HEADER` 240), `menu_logic.h` (`menu_tick`, `menu_view`, `item_hidden`).
- **L1/R1**: en `menu_tick`, L1 o R1 pulsado solo y soltado cambia `g_page` (si se suma otro boton cuenta como atajo, p. ej. el combo de abrir/cerrar).
- **Presets**: `PRESETS[]` en `menu_logic.h` (60 Hz + Filter, 60 Hz, 120 Hz + Filter, 120 Hz, Custom). Campos `fx, blur, unlock, hz, filt`. "+ Filter": filtro on, nitidez 8 (`NFXS-1`), color `PRESET_COLOR` = {0,+1,+1,+1,-2,-1,-2,+1,-1,0,+1}. `preset_guess()` deduce el preset de lo que esta puesto y pasa a Custom al tocar algo. Los 60 Hz van sin unlock (3.4).
- **Aviso** "Unlock + frame gen works well only at 120 Hz": fila `MD_HELP` en `menu_view` + mensajes en `AV_UNLOCK`/`AV_HZ120`.
- **Rehacer tras un cambio de LPZ en el menu**: lo mas probable es conflicto en `menu_logic.h` (enum `IT_*`/`AV_*`/`AF_*`/`AC_*`, `menu_view`, `settings_save`, `settings_load`). Reaplicar fila por fila; luego `python tools/embed_web.py && python tools/check_web_page.py` y revisar `docs/` si cambian las filas.

### 3.4 Unlock de FPS + 120 Hz y la frame gen a 60 Hz
- **Unlock y 120 Hz independientes** (`unlock`, `hz120` en `config.txt`): `shared/unlock.h` (portado de gk-lpz): limite de FPS (4 sitios + globales en vivo), 6 divisores de flip-rate, cueva de 111 B que negocia 120 Hz. VI-Patch manda (3.2). Banderas boot3->mihawk: palabra en `0xE7C6F80 + 0x28`.
- **Frame gen a 120 Hz**: 1 generado por real (comportamiento original de LPZ).
- **A 60 Hz con unlock** (`g_u60 = g_unlock_mode && 20 < hz < 90` en `main.c`, `s->unlock60`, `skipgen` en `blob.c`): control v5 por credito de tiempo: `acc += dt - tp` (0..4 tp), medio credito extra por cada vblank repetido (`u60_starve`), genera si `acc >= tp` y cola `< 3` (o `< 4` con 2 tp de atraso). **Limitacion**: aun asi queda en 30 reales + 30 generados; por eso los presets 60 Hz van sin unlock y el menu/README avisan. No se ha medido en consola; log cada 60 s en `mihawk.txt` (`60 Hz+unlock: ...`).
- **Si LPZ cambia `mh_flip`**: reinsertar el bloque `if (s->unlock60 && s->rate_mode && s->u60_tpf && before) {...}` y la variable `skipgen` (3 marcadores `[unified]` en `blob.c`); revisar `late`/`dup`/`mh_rate` (retiene los 30 Hz del juego cuando `rate_mode == 1`). Campos `u60_*` al final de `mh_state` (no cambiar el orden de lo anterior). El blob no puede pasar de `0x1600` B.

### 3.5 Resolucion y graficos
- **Resolucion Off / 50 / 55 / 60** (`res_pct=0` = Off; 65/67 se quitaron porque crashean): `boot3/main.c` (`return v == 0 ? 0 : ...`), `mihawk/main.c` (`want_kind()` devuelve 0 con Off: MihawkGen sin Guard; `res_mine`).
- **Sombras / reflejos / volumetricos bajos**, tres interruptores (`low_shadows`, `low_reflections`, `low_volumetric` en `config.txt`; sin ellos, se derivan de `gfx_leve`): `boot3/main.c`: `SH_FIX` (`0x3f74417`), `RF_FIX` (`0x3f73f11`), `VOL_FIX` (`0x3f741b9`, `0x3f741c5`) y `cfg_key()`. Menu: `AV_LSH`, `AV_LRF`, `AV_LVOL`; `g_lsh`/`g_lrf`/`g_lvol`. Todos necesitan reiniciar el juego.
- **Clima y vignette**: eliminados (`weather_fix`, `no_vignette`, `VIG_FIX`, `vip_probe`). Al rebasar sobre LPZ nuevo, **no volver a incluirlos**; si LPZ los modifica, descartar esos cambios.

### 3.6 Filtro de imagen (nitidez + color), independiente del generador
- **Fuente**: `source/fx/fx.comp` -> `tools/fx/build_fx.mjs` (glslang wasm + psbc de LPZ) -> `mihawk/fx_k.h` (3 kernels: PHASE 0/1 nitidez en tablero, PHASE 2 color). Se emite al principio de cada lista de GPU, sobre el cuadro real, antes del generador (`lsfg_build.h`: `fx_emit` en las dos listas).
- **Nitidez**: Standard (unsharp con coring) y FSR (RCAS de FidelityFX con denoise); 8 niveles. **Color**: brillo, contraste, saturacion, vibrance, temperatura, gamma, negros, blancos, R/G/B, interruptor `Color filter` (`filtro_color`) en la pagina Color. Parametros: palabras 4..11 del buffer UI (`fx_words`, palabra 4 = `FXON`).
- **Menu**: paginas Filter (2) y Color (3), `fx_txt()` buffers estaticos, `AF_*`/`AC_*`.
- **Nitidez y color independientes**: `fx_want_mode()` = nitidez o color encendidos (y no suspendido); `fx_words()` pone la fuerza a 0 si la nitidez esta apagada y la palabra FXON si hay cualquiera de las dos. Los presets sin filtro apagan los dos (`preset_apply`/`preset_guess`).
- **Puntos sueltos** (`fx.comp`): (1) el pixel es mas claro o mas oscuro que sus 4 vecinos de la cruz a la vez (`pk`/`vl` -> `iso`): es un punto, no una linea ni un borde (esos tienen un vecino igual); en Standard su fuerza baja a 0.08, en FSR x0.1. (2) `nbr()`: un vecino de la cruz que difiere mucho del pixel y cuyos 2 vecinos "de caballo" de ese lado no le acompanan (punto/linea de 1 px) no cuenta en el desenfoque, asi el pixel de al lado no queda con halo. Bordes, lineas y texturas dan lo mismo que antes (comprobado con un modelo de lo mismo en Python, no en consola); las manchas de 2 px siguen igual. Un primer intento (contar 12 vecinos + limitar cada vecino a +-0.14) bajaba la nitidez de todo: no repetirlo. Regenerar con `cd tools/fx && node build_fx.mjs` (el script normaliza CRLF).
- **Fallos**: `g_fb_fx`/`g_fb_modo` + `/data/lpz/suspended.txt`: un fallo suspende el filtro/modo sin tocar `config.txt`; boton Reload.
- **Rehacer**: `lsfg_build.h` es el punto sensible (si LPZ cambia la construccion de listas, volver a insertar `fx_emit` al inicio de ambas). Chequeo: `tools/check_fx.py`. El mount remonta el pipe al cambiar de nivel (`fx_em_teste` es el marcador de fallo).

### 3.7 Contador discreto con temperaturas
- `mihawk/overlay2.comp` -> `tools/fx/build_ov.mjs` -> `overlay2_k.h`: caja arriba a la derecha (`ORG = (3568, 24)`), FPS mostrado, FPS real y CPU/SoC (`sceKernelGetCpuTemperature`, `sceKernelGetSocSensorTemperature`). `lsfg_build.h`: `g_ovmove` redirige los `boxcopy` de la caja 273x112 de (48,48) a (3543,24). Si no caben el Guard y el filtro a continuacion, se usa el contador original de LPZ (`main.c`, comentario "el contador nuevo es ~2 KB mayor").

### 3.8 Interruptor general, recarga en caliente, Reload
- `shared/payload_off.h` (`cfg_payload_off`, `replace_pending`), `auto/main.c` (`another_launcher()`, `replace.req`, `reload.req`), bucle del injector en `mihawk/main.c` (`g_payload_off || replace_pending()`, cada 10 lecturas). Fila *Payload enabled* solo en la web.

### 3.9 Deteccion del juego al cerrarlo y reabrirlo
- `auto/main.c` y `boot3/main.c` `find_game()`: `sz += 16*1024` en el `sysctl` y se ignoran procesos zombi (`ki_stat == 5`) o saliendo (`ki_flag & 0x2000`). El launcher vuelve a vigilar 2 s despues de cerrarse el juego (antes 10 s) y el bucle de espera cierra con `idle(1)`. `game_leaving()` de LPZ se conserva.

### 3.10 Pestana VI-Patch (editar su vipatch.txt)
- **Que**: quinta pestana, solo si existe `/data/vi-patch/vipatch.txt`. Lista las opciones del propio archivo (nombre=0/1) como interruptores y reescribe solo la linea cambiada (comentarios y orden intactos, via archivo temporal + `rename`). No hay boton de recarga (se quito: no hacia falta).
- **Donde**: `source/shared/vipatch_cfg.h` (`vp_installed`, `vp_load`, `vp_save`), `menu_logic.h` (`npages()`, `page_items()`, `vp_win()` ventana de 12 opciones, `vp_change`, pagina 4 en `ui_build`/`menu_view`/`menu_change`/`menu_tab`), `menu_draw.h` (`MD_TABS[5]`, `np`, anchos de pestana segun el texto, `md_view.r[40]`), `web_menu.h` (`np`, `page_items`, `vp_refresh` en cada pedido) y `web_page.html` (`TABS`, `j.np`).
- **Rehacer**: si VI-Patch cambia el nombre/ruta de su archivo, `VP_CFG`. Al cambiar el numero de pestanas, mantener `npages()` como unica fuente.

### 3.10b Guard opcional
- **Que**: `guard=0|1` en `config.txt` (defecto 1) y fila *Guard* en la pagina Main (oculta en HDR). Apagado = la palabra 12 del buffer UI lleva el bit 31 (`FXWORD()` = `0x80000000`, lo mismo que el "gerador puro" de HDR): `vg_guard.comp` y `vg_blur.comp` salen sin hacer nada, queda el generador (MihawkGen o Lossless). Vale al instante (`apply_live`), sin remontar el pipe, y asi el filtro de imagen y el contador nuevo siguen funcionando.
- **Donde**: `menu_logic.h`: `g_guard`, `FXWORD()`, `guard_eff()` (resolucion Off = sin Guard), `IT_GUARD` (enum, texto, `menu_view`, `menu_change`, `item_hidden`), ayuda de `AF_ON`, `settings_load/save`; `MODO_NAME[6/7]` sin "+ Guard".
- **Descartado**: usar el pipe 0 (MihawkGen sin Guard, `want_kind()` -> 0): no emite el filtro, y trae el contador antiguo. No lo repitas.
- **Guard: original de LPZ + limpieza de puntos**: `vg_guard.comp` y `guard_k.h` son los de LPZ sin tocar (los intentos de recompilar el Guard con psbc (v2-v4) lo dejaban como apagado en consola: no volver a hacerlo; `tools/fx/build_guard.mjs` queda solo como referencia). La limpieza es `fx.comp` PHASE 3 (`FX3_*` en `fx_k.h`): clamp de cada pixel al rango [2o menor, 2o mayor] de sus 8 vecinos por canal, mezcla `smoothstep(0.04, 0.10)`, no hace nada con los bits 30/31 de la palabra 12 (HDR / Guard apagado). Se emite en `lp_build_stream` justo despues del pase `lp_is_guard` (pase sintetico `DSP` con `{-3, -11}`, tablas en `g_fx_tbl + 128 + k*64`, codigo tras el del filtro; `g_dsp`). La lista doble (4o buffer) no lleva Guard ni limpieza. `guard_clean=0` la apaga (`g_gclean` se conserva al guardar).
- **Si LPZ cambia los bits de la palabra 12**: revisar `vg_guard.comp` (`F & 0x80000000u`).

### 3.11 Avisos como VI-Patch
- `shared/notify_cfg.h` define `kuri_note()`: `sceKernelSendNotificationRequest(0, &n, sizeof n, 0)` con `struct { char pad[45]; char msg[3075]; }` (lo mismo que `notify()` de `ref/VI-Patch/src/vipatch.c`) + `klog_printf("[Kuri-LPZ] ...")`. Los tres `notify()` (`auto`, `boot3`, `mihawk`) solo llaman a `kuri_note()`; no queda `sceNotificationSend`/`InteractiveToastTemplateB`. El simbolo esta en `libkernel_web`. Si LPZ agrega otra via de aviso, pasarla por `notify()`.

### 3.13 Portado de LPZ-Framegen v1.3.2 / v1.3.3 (la base de los parches sigue siendo v1.3.1, `fe2793c`)
Lo que LPZ ya habia tomado de este fork (cueva en `.eh_frame`, `vi_guard.h`, estado en `0xDC86000`) NO se vuelve a portar; el Guard de la v1.3.3 es el de la v1.3.1 (ya igual al nuestro) y su cambio de subtitulos de la v1.3.2 se deshizo alli. Si se actualiza la base, mirar solo esto:
- **0037/0039 (HDR + 2a salida de video)**: `source/boot3/mkcave3.py` (copia de upstream, `cave.h` identico byte a byte: 491 B): tipo de memoria 12 del 3er buffer en HDR (el 11 colgaba la consola al cerrar el juego en HDR), guarda y devuelve la entrada de la 2a salida de video (antes las dos registraban NUESTRO buffer). La rutina ahora LLAMA a RegisterBuffers2 y vuelve con `ret`: `boot3/main.c` ya no parchea un `jmp` (`CAVE_REG2`/`CAVE_JMP_REL_OFF` desaparecen de `cave.h`), `zero[0x68]`, `opts = 1` siempre (`hdr_mode` se ignora). **`UL_FLAGS_OFF` pasa de 0x28 a 0x64** (`shared/unlock.h`): +0x28..+0x60 son de la rutina. `tools/verify_reloc.py` reescrito (desensamblado real: llamada del gancho, ningun salto relativo externo, `movabs REG2`, termina en `ret`).
- **0040 reintento del `.eh_frame`** (`boot3/main.c`, `eh_fails`, hasta 1500): boot3 pilla el juego en el 1er ms y el modulo puede no estar entero en la lista.
- **0039/0040 proteccion de pantalla** (`blob.c`, `state.h`, `mihawk/main.c`): el blob compara cada cuadro los buffers 0/1 de la tabla (`0xE3BEE20/40`), el byte de reset (`0xE3BDD40`) y el formato (`MH_FMT_ADDR`) con los de la puesta en marcha y para (`disp_trip`, `req_stop`) si cambian; `disp_settle` espera 8 s estables antes de arrancar; `fg_stopped()` impide subir datos o re-encender una rutina ya parada; el desmontaje libera `va`/`phys` una sola vez. El blob crece (5675 B): `EH_BLOB_MAX` 0x1700, `EH_SPAN` 0x1A00 y el wrapper de 120 Hz pasa a `EH_F120_OFF` 0x1900; limites en `tools/build_mihawk.sh` y `source/mihawk/build.sh`.
- **0046/0048 `1080p` de VI-Patch**: boot3 aplica la resolucion de LPZ aunque VI-Patch tenga `1080p=1` (si VI-Patch ya toco ese punto, `apply_fix_group` ve otros bytes y no escribe); si aun asi la frame gen se niega, el aviso pide poner `1080p=0` (`g_why`). Excepcion consciente a "VI-Patch manda" (pedida por el usuario).
- **Textos (0041/0042/0049)**: avisos de LPZ v1.3.3 con la marca "Kuri - LPZ" y diciendo "frame generation" (no "60 FPS", por el unlock): `notify_fail()` + marca `/data/lpz/boot3_avisou` para que el launcher no repita un aviso generico; sin aviso de "HDR experimental"; aviso de parada con motivo (`g_why`) y sin aviso al cerrar el juego (`game_state(pid) != 2`); aviso de pantalla cambiada; la opcion `120 Hz` de VI-Patch se nombra en el aviso de 120 Hz. Todo sigue pasando por `kuri_note()` (aviso de depuracion + klog). NO portado: `LPZ_LOG.txt` unico, "Report a problem".

### 3.12 Nombre, version, sin avisos de LPZ
- Nombre *Kuri - LPZ*, version `v1.0` (avisos, cabecera web, cabecera del menu), sin comprobacion de versiones (el comentario esta en `auto/main.c` ~linea 104), sin "Report a problem". Al portar, mantener el nombre en los textos nuevos de LPZ.

## 4. Chequeos y su significado
| Chequeo | Falla si |
|---|---|
| `check_regions.py` | una region mia solapa la de VI-Patch, o VI-Patch usa el `.eh_frame` del juego |
| `check_shared_sites.py` | un sitio compartido lleva bytes distintos a los de VI-Patch |
| `verify_reloc.py`, `verify_f120.py` | la aritmetica de reubicacion de las cuevas es incorrecta |
| `check_fx.py` | la ABI de los kernels del filtro no coincide con lo que espera el injector |
| `check_web_page.py` | el JS de la pagina no compila o un onclick lanza error |
| `build.sh` | el blob supera `0x1600` B o difiere entre dos bases |

## 5. Version actual y pendientes
- Release: `Kuri-LPZ.elf` v1.0 (https://github.com/kuribox/LPZ-kuri/releases).
- Sin verificar en consola: 60 Hz + unlock (se sabe que se queda en 30 reales), filtro, contador, Reload, suspension de fallos, recarga en caliente, deteccion al reabrir.
- `docs/ARCHITECTURE.md` es el diario de decisiones (en orden cronologico; las partes de v2-v4 del 60 Hz estan superadas por 3.4); `docs/overlaps.md` es el analisis de solapes con VI-Patch (commits analizados indicados arriba).
