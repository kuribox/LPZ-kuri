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

## Desbloqueo de FPS + framegen (portado de gk-lpz, con el framegen de LPZ)
Un solo ELF hace las dos cosas: el framegen de LPZ (MihawkGen/Lossless + Guard + menu) y el desbloqueo de gk-lpz (60 FPS reales,
HDMI 120 Hz, divisores de flip-rate). Config en `/data/lpz/config.txt`: `unlock=1` (por defecto) o `unlock=0` (modo LPZ clasico: 30 reales / 60 Hz).
Tambien esta en el menu (More settings -> "FPS unlock (60 + 120 Hz)") y en la pagina web de LPZ.

Quien manda en cada dominio (se decide al abrir el juego, leyendo `vipatch.txt`, sin depender del orden de carga):

| Dominio | Si VI-Patch lo tiene activo | Si no |
|---|---|---|
| Limite de FPS (4 sitios + globales en vivo) | VI-Patch (`60 FPS`/`40 FPS`): LPZ no escribe nada y adapta el framegen | `boot3` aplica el limite de 60 (gk-lpz), `mihawk` ajusta los globales en vivo |
| HDMI 120 Hz (slot `sceVideoOutOpen`) | VI-Patch (`120 Hz`): LPZ no engancha el slot | LPZ negocia con la cueva de 111 B en el `.eh_frame` (gk-lpz/HSgod) |
| 6 divisores de flip-rate | idempotentes: mismos bytes que VI-Patch (`tools/check_shared_sites.py`) | los pone LPZ tras confirmar 120 Hz |

Con el desbloqueo activo (propio o de VI-Patch), `mihawk` apaga el piso de 28 ms por cuadro y el aviso "tu PS5 saca 120 Hz" (ambos eran del modo 30 FPS).
Si el desbloqueo propio no puede aplicarse (sitios distintos del original), LPZ sigue en modo clasico y lo dice en `boot3.txt`.

Banderas entre `boot3` y `mihawk`: palabra en `0xE7C6F80 + 0x28` = `0x12000000 | bit0 (limite propio) | bit1 (HDMI propio)`.
Memoria nueva: status 120 Hz en `0xDC86F00` (cola de la pagina del estado), simbolos en `0xA3EDA00`, cueva en `.eh_frame + 0x1800`.
Resolucion: igual que LPZ/gk-lpz, 50 % o 60 % (menu/`res_pct`); con desbloqueo se recomienda 50 %. `1080p` de VI-Patch manda sobre ella.

## Sin verificar en consola (desbloqueo)
- Que la negociacion 120 Hz desde el `.eh_frame` se comporte como la de gk-lpz (mismo codigo, otra direccion).
- Que el framegen de LPZ (cola de 2 flips por cuadro, gancho `SetFlipRate`) mantenga un ritmo limpio a 120 Hz con cuadros reales de 40-60 FPS:
  gk-lpz lo probo con su propia version simplificada, no con la de LPZ. Si ves tirones, prueba `unlock=0` y avisa.

## Resolucion (Render resolution) y nombre
- Valores: **50 / 55 / 60 %** y **Off (normal)**. El boton/web recorre 50 -> 55 -> 60 -> Off. `res_pct=0` en `config.txt` = Off. 65/67 % se quitaron (crashean el juego al abrir; antes ya se recortaban a 60).
- **Off** = LPZ no toca la resolucion (el juego usa la suya, ~67 % en 4K). El Guard esta dimensionado para texturas <= 2304x1312 (60 %), asi que con Off se usa el **MihawkGen sin Guard** (`want_kind() == 0`); se pierden los arreglos del Guard (cabeza/pelo, subtitulos). Sin verificar en consola.
- Con Off o con `1080p`/`720p` de VI-Patch activos, `mihawk` ya no "restaura" la resolucion (`enforce_needs`).
- Nombre visible: **Kuri - LPZ** (avisos, titulo y cabecera de la web, cabecera del menu del juego). Version mostrada: `v1.0`. Los comentarios de atribucion del codigo original se mantienen (GPL-3.0).
- El aviso de versiones nuevas del LPZ original esta desactivado (apuntaba a las releases de Lilpez y habria sugerido sustituir este build).

## Sobre la nitidez
No hay upscaler FSR. El juego baja su resolucion interna y su propio escalador (TAA2U) la sube. Lo unico de FSR es **RCAS** (`rcas.comp`, MIT), que se aplica **solo al cuadro generado** para igualarlo a los reales; el ajuste "Sharpness" (0-6, defecto 4) regula esa fuerza. Los cuadros reales no se sharpean.

## Interruptor general ("Payload enabled", solo en la pagina web)
- Fila **Payload enabled (master switch)** en *More settings* de la web (no aparece en el panel del juego ni se alcanza con el mando). Guarda `payload_off=1` en `/data/lpz/config.txt`.
- Con el interruptor **apagado**: el launcher (`auto`) no dispara boot3 ni el injector y solo sigue sirviendo la pagina para poder volver a encenderlo; si boot3 ya estaba esperando, al ver el juego sale sin parchear; si el injector llega a arrancar, sale sin enganchar nada. Con eso LPZ no escribe nada en el juego en ese arranque.
- Apagarlo **con el juego abierto**: el injector hace su desmontaje normal (devuelve el controle y la tasa, para la lista de GPU, desinstala el gancho) y sale; la pagina vuelve al launcher. Lo que boot3 ya parcheo (resolucion, arreglos, rutina del 3er buffer) no se puede deshacer en caliente y queda hasta reiniciar el juego.
- Encenderlo de nuevo: vale desde el **siguiente arranque del juego** (no se vuelve a montar a mitad de partida).
- La lectura es del disco (`shared/payload_off.h`), no depende del menu.

## Filtro de imagen (nitidez + color), independiente del generador
- Menu del juego / web: *More settings* > **Image filter** (pagina 2). Interruptor, **Sharpen** (Off, 1-8; defecto 4) y deslizadores -10..+10 de **Brightness, Contrast, Saturation, Vibrance, Temperature, Gamma**, mas *Reset colors*. Config: `filtro`, `filtro_nitidez`, `filtro_brillo`, ... en `/data/lpz/config.txt`. Apagado por defecto. Solo SDR.
- Donde actua: sobre el **cuadro real** del juego, al **principio de cada lista de GPU** (antes de que el generador lo lea). El generado hereda el ajuste porque interpola cuadros ya ajustados, asi que no hay parpadeo entre reales y generados. El contador de FPS y el menu se dibujan despues (sin filtrar). Funciona con MihawkGen + Guard y con Lossless (todos los pipes de `lsfg_build.h`, tambien la lista doble y la lista "solo el juego" con la frame gen apagada). No con el pipe 0 (MihawkGen sin Guard / resolucion Off).
- Implementacion: `source/fx/fx.comp` -> glslang (wasm) -> psbc (wasm de LPZ, el mismo compilador del Lossless Builder) -> `source/mihawk/fx_k.h` (3 kernels: PHASE 0/1 = nitidez, PHASE 2 = solo color). Se regenera con `cd tools/fx && npm i @webgpu/glslang && node build_fx.mjs`. El injector no los mete en la tabla del pipe: los coloca en el espacio libre de la alocacion, tras el Guard, con sus 2 tablas de descriptores (imagen en +0x00, buffer UI en +0x20), y emite 1 (color) o 2 (nitidez) dispatches en `fx_emit()` (lsfg_build.h).
- Parametros: palabras 4..11 del buffer UI (palabra 4 = "FXON"; sin ella el kernel no hace nada), escritas en `ui_build()` y `apply_live()`: los deslizadores valen al instante.
- Nitidez en el sitio: RCAS lee 4 vecinos y en el sitio eso es una carrera entre grupos. Se hace en 2 pasadas tipo tablero (pares leyendo impares; luego impares leyendo pares ya ajustados): sin carreras ni buffer extra.
- Encender/apagar el filtro o pasar la nitidez de Off a un nivel cambia las listas: el injector **remonta el mismo pipe** al cerrar el menu (unos segundos, como cambiar de generador). Si el montaje cae antes de 15 s, `/data/lpz/fx_em_teste` hace que la proxima vez arranque con el filtro apagado.
- `tools/check_fx.py` (en `build_all.sh`) verifica la ABI de los kernels. NO verificado en consola.

## Filtro de imagen v2, 120 Hz aparte
- **Paginas**: More settings > Image filter (pagina 2: On/Off, *Sharpen mode*, *Sharpen*, enlace a Color, *Reset to default*) > Color (pagina 3: Brightness, Contrast, Saturation, Vibrance, Temperature, Gamma, **Blacks, Whites, Red, Green, Blue**, *Reset colors*). Los valores de las filas viven en buffers estaticos (`fx_txt`): antes eran variables locales y la web las veia vacias o con basura.
- **Nitidez**: *Standard* = unsharp de cruz con el sobreimpulso limitado al 30 % del rango local, 8 niveles (k = 0.5 .. 4.2, defecto 4 = 1.5). *FSR (RCAS)* = el paso de nitidez de FSR 1 (escala 2^-stops, 8 niveles). No hay EASU: el juego ya sube su resolucion interna a 4K con su propio escalador, asi que no hay una imagen de baja resolucion que escalar.
- **Color**: negros/blancos (puntos de nivel, como Lightroom: + sube sombras / aclara blancos), ganancia por canal R/G/B, temperatura, contraste, brillo, saturacion, vibrance y gamma, en ese orden. Parametros empaquetados como int8 en las palabras 5..7 del buffer UI (8 = fuerza, 9 = modo).
- **120 Hz aparte** (`hz120`, defecto 1): la negociacion HDMI a 120 Hz (`ul_f120_negotiate`) solo corre con `hz120=1`; el desbloqueo de FPS (`unlock`) funciona con o sin ella. Ambos aplican al abrir el juego.
- **Unlock y 120 Hz son independientes**: `unlock` quita el limite de FPS (60 reales) con la pantalla a 60 o a 120 Hz; `hz120` solo decide si se pide 120 Hz al HDMI. La frame gen genera lo que pueda en ambos casos (a 60 Hz la pantalla solo muestra 60 cuadros). Sin verificar a 60 Hz: VI-Patch dice que su "60 FPS" necesita 120 Hz forzado.

## Filtro v3 (nitidez de radio 2 px, 3 dispatches), reset arreglado y desbloqueo a 60 Hz
- **Filtro**: 3 dispatches sobre el cuadro real: PHASE 0 y 1 = nitidez en tablero de ajedrez (cruz de 4 vecinos + 8 "de caballo" (+-2,+-1)/(+-1,+-2): todos de paridad contraria, sin carreras) y PHASE 2 = color en todos los pixeles. La nitidez va en el espacio del juego, ANTES del color, y ya no se evalua el color en los vecinos. El radio de ~2 px es lo que se nota sobre una imagen que el juego ya reescalo (el de 1 px de la v2 daba ~5 % de cambio en un borde suave). Encender el filtro monta siempre las 3; cambiar el nivel de nitidez (incluso Off <-> nivel) es en vivo y solo On/Off remonta el pipe. Cada 60 s mihawk.txt registra las palabras 4..9 que ve la GPU ("filtro: modo ..., palabras UI ...").
- **Reset**: el onclick de la web usaba `r.on`, una variable que solo existe al construir la cadena (al hacer clic daba ReferenceError y no pasaba nada). Ahora `ask(flag)`. `tools/check_web.py` ejecuta los onclick generados con act/go de mentira y falla si el Reset pide confirmacion o no llama a act.
- **Desbloqueo con la pantalla a 60 Hz**: la frame gen mete 2 trocas por cuadro del juego (generado + real) y la pantalla consume 60/s, asi que el limitador de cola frenaba el juego a 30 reales. Con `unlock60` (lo activa mihawk al medir < 90 Hz con el desbloqueo activo) el blob ya no espera: si la cola de la pantalla ya tiene >= `fila_max` pendientes ese cuadro NO se genera (lista "solo el juego", 1 troca), si hay sitio se genera. Resultado: reales hasta 60, generados los que quepan en los 60 que muestra la pantalla (40 reales -> ~20 generados). A 120 Hz no cambia nada. SIN VERIFICAR en consola.

## Filtro v4, 60 Hz dinamico
- **Color filter On/Off** (pagina 2, justo encima de "Color adjustments"; `filtro_color`): con Off las palabras de color van a 0 (neutro) y se conservan los valores. Vale al instante, sin remontar. En la pagina de color del juego no hay fila libre (las filas 12/13 son la ayuda), por eso vive en la pagina 2.
- **Ruido**: Standard con coring (el detalle < 0.006 no se amplifica); FSR con el RCAS_DENOISE de FidelityFX (la nitidez baja donde el pixel difiere mucho de la media de sus vecinos). Limitacion conocida: la fase 1 del tablero lee vecinos ya afilados por la fase 0, asi que los pixeles impares se afilan algo menos; no hay buffer intermedio seguro para evitarlo.
- **60 Hz + desbloqueo**: acumulador en blob.c: la pantalla consume 1 actualizacion por `u60_tpf` (16,67 ms); cada cuadro real gasta 1 y se genera solo si sobra >= 1 (35 reales -> ~25 generados; 45 -> 15; >= 60 -> 0; 30 -> 30). Guarda: no genera si la cola tiene >= 3 pendientes. A 120 Hz se mantiene el modo de 2 trocas por cuadro. SIN VERIFICAR en consola.

## Contador discreto, web, 60 Hz v2
- **Contador** (`source/mihawk/overlay2.comp` -> `tools/fx/build_ov.mjs` -> `overlay2_k.h`): mismo pase, misma caja (273x112 en 48,48), misma ABI (1 imagen, 3 push, 6 SGPR; rsrc1/rsrc2 iguales a los del contador de LPZ). Panel de 248x58 (34 sin temperaturas) con "60 FPS  GAME 35" y "CPU 62  SOC 55". Las temperaturas viajan en los bits 8..23 del push `on` (`sceKernelGetCpuTemperature`, `sceKernelGetSocSensorTemperature(0)`). Es ~2 KB mayor que el de LPZ: solo se usa si caben ademas el Guard y el filtro; si no, el de LPZ (`overlay_k.h`). El log dice cual se eligio.
- **Sin "Report a problem"** (menu del juego y web). **Web**: 360 px, 14 px, acento naranja.
- **60 Hz**: el acumulador admite credito hasta 3 tp y deuda hasta 1 tp; guarda de cola 4 pendientes.

## Fallos sin tocar la configuracion, Reload, contador arriba a la derecha, rediseno
- **Suspension**: `g_fb_fx` / `g_fb_modo` (menu_logic.h) + `/data/lpz/suspended.txt`. Un fallo (marcador `fx_em_teste` / `modo_em_teste` encontrado al arrancar, o fallo al remontar el filtro) suspende SOLO esa sesion y las siguientes hasta pulsar Reload; `config.txt` sigue con `filtro=1` / `modo=...` (settings_save escribe `g_fx.on || g_fb_fx` y `g_modo_saved`). El aviso sale por notificacion, banner en la web y fila en el menu del juego. Reload borra la suspension y crea `/data/lpz/reload.req`; el launcher lo ve en su bucle del juego, crea `replace.req` (el injector se retira), borra los marcadores y lanza el injector otra vez. Cambiar a mano el generador / el interruptor del filtro tambien levanta la suspension.
- **Correccion del relevo**: el bucle del injector solo miraba `g_payload_off` (su propia variable), no `replace.req`; el relevo en caliente del commit anterior no habria desmontado el injector. Ahora mira `replace_pending()` cada 10 lecturas.
- **60 Hz**: vuelven los parametros de la v2 (credito 0..2tp, guarda de cola < 3 pendientes): con < 4 la cola llena frenaba al juego en 30 reales.
- **Contador**: `ORG = (3568, 24)` en overlay2.comp; en `lp_emit` los boxcopy de la caja 273x112 se redirigen de (48,48) a (3543,24) (`g_ovmove`, solo si se usa el contador nuevo; el de LPZ no se puede mover).
- **Web**: `source/mihawk/web_page.html` (fuente) -> `tools/embed_web.py` -> `web_html.h`. Pestanas, barra de progreso mientras hay peticiones, timeout de 5 s con AbortController y reintento, indicador Live/Reconnecting/Offline; el servidor atiende hasta 5 conexiones por vuelta. **Menu del juego** (`menu_draw.h`): pestanas, tarjeta de opciones, deslizadores, altura de fila adaptable. Vista previa: compilar menu_draw.h a wasm32 (ver historial del proyecto).

## 60 Hz + unlock v4, pestanas L1/R1, presets, sin clima/vignette
- **Por que quedaba en 30 / 55-57**: el control por tiempo mide el intervalo entre reales, pero cuando sobra un generado la cola de la pantalla
  frena al juego, el intervalo crece y el control pide aun mas generados (realimentacion positiva). Reproducido con un simulador
  (cola FIFO de trocas, vblank 16,67 ms, 2 buffers reales + 1 del generado): "siempre generar" da 30 reales con cualquier GPU.
- **v4 (blob.c)**: con 0 en cola genera si el intervalo medio > hasta-el-proximo-vblank + 1 tp + margen; con 1 en cola, si > ... + 2 tp; con 2+, nunca.
  La fase sale de `sceVideoOutGetVblankStatus` (tsc del ultimo vblank). El margen se adapta: -tp/2 por cada vblank sin imagen nueva
  (vblanks - trocas hechas desde el cuadro anterior), +tp/96 por cuadro (prioridad a los reales). Campos nuevos al final de mh_state.
  Log cada 60 s: "60 Hz+unlock: ... generados, ... reales sin generado, ... vblanks sin imagen nueva, margen, intervalo medio".
- **Pestanas**: L1/R1 apretado solo y soltado cambia de pagina (si se suma otro boton es un atajo y no cuenta).
- **Presets**: 60 Hz (unlock, sin 120 Hz), 120 Hz (unlock + 120 Hz), Custom. El preset se deduce de lo que esta puesto (preset_guess).
- **Clima / vignette**: fuera de boot3 y del menu; config.txt ya no los escribe.
- **Filtro de color**: el interruptor (AC_COL) es la primera fila de la pagina Color.

## 60 Hz v5, presets con filtro, graficos de HSgod, ELF Kuri-LPZ.elf
- **v4 descartada**: `pend` se lee cuando la CPU envia el cuadro, con trabajo de GPU aun en curso, asi que casi nunca es 0/1 y v4 casi no generaba (<49).
- **v5 (blob.c)**: credito en tiempo como v2 (0..4 tp) + medio credito por cada vblank repetido; genera con cola < 3, o con cola < 4 si el atraso
  llega a 2 actualizaciones. Prioridad: 60 en pantalla; despues, reales.
- **Presets**: 60 Hz + Filter, 60 Hz, 120 Hz + Filter, 120 Hz, Custom. "+ Filter" = filtro on, nitidez 8, color {0,+1,+1,+1,-2,-1,-2,+1,-1,0,+1}.
  El modo de nitidez (Standard/FSR) no cuenta para el preset.
- **Graficos**: low_shadows / low_reflections / low_volumetric en config.txt, aplicados por boot3 (SH_FIX, RF_FIX, VOL_FIX). Sin las claves, salen de gfx_leve.
- **Salida**: build/Kuri-LPZ.elf.

## Unlock solo a 120 Hz, deteccion del juego tras cerrarlo
- 60 Hz + unlock + frame gen queda en 30 reales + 30 generados: documentado como limitacion; los presets 60 Hz van sin unlock; aviso en el menu y la web.
- Launcher: tras cerrar el juego espera 2 s (antes 10) y relanza boot3. find_game (launcher y boot3) ignora procesos zombi o saliendo y deja margen en sysctl.
  Antes: si el jugador volvia a entrar en esos 10 s, o el proceso viejo seguia como zombi, boot3 veia "el juego ya abierto", salia y esa sesion quedaba sin el mod.

## Pestana VI-Patch y Guard opcional
- Pestana VI-Patch: solo si existe `/data/vi-patch/vipatch.txt`; edita una linea por cambio. El boton de recarga se quito (no hacia falta).
- Guard opcional (`guard=0`): bit 31 de la palabra 12 (ver docs/PORTING.md 3.10b); instantaneo, MihawkGen y Lossless, el filtro sigue. Nitidez y color independientes; la nitidez no resalta puntos aislados (3.6).
