/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "deadlines.h"

void deadlines_note(Deadlines *deadlines, uint32_t deadline)
{
    if (!deadlines->armed || (int32_t) (deadline - deadlines->earliest) < 0) {
        deadlines->earliest = deadline;
        deadlines->armed = true;
    }
}

bool deadlines_due(const Deadlines *deadlines, uint32_t now)
{
    return deadlines->armed && (int32_t) (now - deadlines->earliest) >= 0;
}

void deadlines_clear(Deadlines *deadlines)
{
    deadlines->armed = false;
    deadlines->earliest = 0;
}
