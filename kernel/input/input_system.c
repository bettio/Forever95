/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "input_system.h"

/*
 * One per machine, like the devices feeding it; zeroed storage is an empty
 * ring, so it is ready before any driver starts.
 */
static InputRing system_ring;

InputRing *input_system_ring(void)
{
    return &system_ring;
}
