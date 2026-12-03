// SPDX-License-Identifier: GPL-3.0-or-later
// Kuri - LPZ (derivative of LPZ Framegen by Lilpez, GPL-3.0-or-later)
/* [unified] Avisos como VI-Patch: aviso simple de depuracion de la PS5 (sceKernelSendNotificationRequest, tipo 0: rapido, sin
 * plantilla ni centro de notificaciones) + copia al klog. Sustituye al sceNotificationSend (InteractiveToastTemplateB) de LPZ. */
#pragma once
#include <stdio.h>
#include <string.h>
#include <ps5/klog.h>
typedef struct { char pad[45]; char msg[3075]; } kuri_notify_t;
int sceKernelSendNotificationRequest(int, kuri_notify_t *, size_t, int);
static void kuri_note(const char *msg) {
  kuri_notify_t n; memset(&n, 0, sizeof n);
  snprintf(n.msg, sizeof n.msg, "%s", msg);
  klog_printf("[Kuri-LPZ] %s\n", msg);
  sceKernelSendNotificationRequest(0, &n, sizeof n, 0);
}
