/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* Kick wakes both clients at once, so that their second calls meet at the server. */

#include "microkit.h"

void init(void)
{
    microkit_notify(0);
    microkit_notify(1);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
