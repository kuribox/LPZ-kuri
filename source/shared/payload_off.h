/* [unified] interruptor general: payload_off=1 en /data/lpz/config.txt (lo cambia la pagina web).
 * Con el interruptor puesto, el launcher no dispara boot3 ni el injector, boot3 no parchea el juego y el injector no engancha nada:
 * el payload no hace NADA (solo sigue sirviendo la pagina web para volver a encenderlo). Se lee del disco, sin depender del menu. */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int cfg_payload_off(void) {
  FILE *c = fopen("/data/lpz/config.txt", "r"); int v = 0;
  if (c) { char l[128]; while (fgets(l, sizeof l, c)) if (!strncmp(l, "payload_off=", 12)) v = atoi(l + 12); fclose(c); }
  return v != 0;
}
