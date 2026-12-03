// SPDX-License-Identifier: GPL-3.0-or-later
// Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
/* [unified] Los avisos van al registro de depuracion de la PS5 (klog: klogsrv, puerto 3232): mas rapido y sin tapar la pantalla.
 * "notify=1" en /data/lpz/config.txt vuelve a mostrarlos tambien como aviso emergente del sistema. */
#pragma once
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ps5/klog.h>
static int kuri_popups(void) {
  int v = 0; FILE *c = fopen("/data/lpz/config.txt", "r");
  if (c) { char l[128]; while (fgets(l, sizeof l, c)) if (!strncmp(l, "notify=", 7)) v = atoi(l + 7); fclose(c); }
  return v;
}
