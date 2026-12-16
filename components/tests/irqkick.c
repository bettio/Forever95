/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* Started after irqtest is ready, it notifies irqtest once: the kick (ADR-380). */

#include "microkit.h"

#define IRQTEST 0U

void init(void)
{
    microkit_notify(IRQTEST);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
