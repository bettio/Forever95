/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Kick wakes both clients at once, so that their second calls meet at the
 * server. Then it notifies the server and calls it at once, so that the
 * server finds both waiting: the notification is to come first.
 */

#include "microkit.h"

#define SERVER 2

void init(void)
{
    microkit_notify(0);
    microkit_notify(1);
    microkit_notify(SERVER);
    microkit_ppcall(SERVER, microkit_msginfo_new(9, 0));
}

void notified(microkit_channel ch)
{
    (void) ch;
}
