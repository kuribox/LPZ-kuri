// SPDX-License-Identifier: GPL-3.0-or-later
// Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
/* [unified] interruptor general: payload_off=1 en /data/lpz/config.txt (lo cambia la pagina web).
 * Con el interruptor puesto, el launcher no dispara boot3 ni el injector, boot3 no parchea el juego y el injector no engancha nada:
 * el payload no hace NADA (solo sigue sirviendo la pagina web para volver a encenderlo). Se lee del disco, sin depender del menu. */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
/* [unified] recarga en caliente: un launcher nuevo crea /data/lpz/replace.req; mientras exista (y tenga < 60 s) el payload viejo se comporta como apagado:
 * el injector desmonta sus ganchos en vivo y el launcher viejo sale. El nuevo borra el archivo cuando el viejo ya se fue. */
static int replace_pending(void) { struct stat s; return !stat("/data/lpz/replace.req", &s) && (long)time(NULL) - (long)s.st_mtime < 60; }
static int cfg_payload_off(void) {
  if (replace_pending()) return 1;
  FILE *c = fopen("/data/lpz/config.txt", "r"); int v = 0;
  if (c) { char l[128]; while (fgets(l, sizeof l, c)) if (!strncmp(l, "payload_off=", 12)) v = atoi(l + 12); fclose(c); }
  return v != 0;
}
