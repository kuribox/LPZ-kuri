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

## Sharpen real frames (rama `feature/real-sharpen`, EXPERIMENTAL, apagado por defecto)
- Menu > More settings > **Sharpen real frames** (config `nitidez_real=1`). Aplica RCAS (FSR1, MIT) a cada cuadro REAL del juego, como el sharpen de Lossless en PC. El ajuste *Sharpness* sigue siendo del cuadro generado.
- Implementacion: nuevo pipe **MGS (kind 10)** = pipe MG + 2 pasos (`boxcopy` cuadro real -> rascunho 4K lineal, `rcas` rascunho -> cuadro real), insertados tras el `vg_blur` del cuadro real y antes de restaurar los pixeles limpios bajo el contador/menu (el texto de LPZ no se afila). Lo genera `tools/gen_mgs.py` a partir de `lsfg_pipe_mg.h` (que no se toca; MGS reutiliza sus kernels, imagenes, codigo y pesos). `tools/check_mgs.py` verifica que solo hay esos 2 pasos y que caben las tablas (327168 B de 327680 B).
- Con la opcion **apagada** se usa el pipe MG de siempre (kind 9): coste cero. Activarla/desactivarla cambia de pipe al cerrar el menu (como cambiar de generador, unos segundos).
- Fuerza fija: RCAS `2^-1.2` (= 0.435; `python tools/gen_mgs.py <stops>` para otra; menos stops = mas fuerte). No hay slider: el blob de la GPU tiene solo un hueco para el valor del RCAS del cuadro generado.
- Solo con MihawkGen + Guard y resolucion 50/55/60 % (no con "Off", que usa el pipe sin Guard, ni con Lossless).
- Seguridad: si el pipe 10 no monta o cae en los primeros 15 s, la opcion se apaga sola y avisa.
- Limitacion conocida: el cuadro real afilado pasa a ser el "anterior" de la siguiente interpolacion, asi que el generado se mezcla de uno afilado y otro sin afilar. Sin probar en consola.

## Interruptor general ("Payload enabled", solo en la pagina web)
- Fila **Payload enabled (master switch)** en *More settings* de la web (no aparece en el panel del juego ni se alcanza con el mando). Guarda `payload_off=1` en `/data/lpz/config.txt`.
- Con el interruptor **apagado**: el launcher (`auto`) no dispara boot3 ni el injector y solo sigue sirviendo la pagina para poder volver a encenderlo; si boot3 ya estaba esperando, al ver el juego sale sin parchear; si el injector llega a arrancar, sale sin enganchar nada. Con eso LPZ no escribe nada en el juego en ese arranque.
- Apagarlo **con el juego abierto**: el injector hace su desmontaje normal (devuelve el controle y la tasa, para la lista de GPU, desinstala el gancho) y sale; la pagina vuelve al launcher. Lo que boot3 ya parcheo (resolucion, arreglos, rutina del 3er buffer) no se puede deshacer en caliente y queda hasta reiniciar el juego.
- Encenderlo de nuevo: vale desde el **siguiente arranque del juego** (no se vuelve a montar a mitad de partida).
- La lectura es del disco (`shared/payload_off.h`), no depende del menu.
