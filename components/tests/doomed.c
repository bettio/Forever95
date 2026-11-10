/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* A server that faults on the first call it takes, leaving its caller waiting for good. */

#include "microkit.h"

void init(void)
{
}

void notified(microkit_channel ch)
{
    (void) ch;
}

microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo)
{
    (void) ch;
    (void) msginfo;

    /* Page 0 is never mapped. */
    __asm__ __volatile__("movl $0, 0" : : : "memory");

    return microkit_msginfo_new(0, 0);
}
