/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "step_time.h"

uint32_t step_time_left(uint32_t least, uint32_t began, uint32_t now)
{
    uint32_t stayed = now - began;

    return stayed < least ? least - stayed : 0;
}
