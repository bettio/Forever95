/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_level.h"

#define KNOWN                                                                                      \
    (DDRAW_LEVEL_FULLSCREEN | DDRAW_LEVEL_ALLOWREBOOT | DDRAW_LEVEL_NOWINDOWCHANGES |              \
     DDRAW_LEVEL_NORMAL | DDRAW_LEVEL_EXCLUSIVE | DDRAW_LEVEL_ALLOWMODEX)

/*
 * Normal or exclusive, never both; exclusive always with full screen and a
 * window, one owner at a time; normal takes no window, or a real one. In
 * what order DirectX 3 checks, and whether it refuses flags it does not
 * know, is PROVISIONAL until Q106DDRW's and Q106FULL's level cases.
 */
ddraw_level_answer_t ddraw_level_check(uint32_t flags, bool window, bool window_valid,
                                       bool held_elsewhere)
{
    bool normal = (flags & DDRAW_LEVEL_NORMAL) != 0;
    bool exclusive = (flags & DDRAW_LEVEL_EXCLUSIVE) != 0;
    bool full_screen = (flags & DDRAW_LEVEL_FULLSCREEN) != 0;

    if ((flags & ~KNOWN) != 0 || normal == exclusive || exclusive != full_screen) {
        return DdrawLevelInvalid;
    }
    if ((flags & DDRAW_LEVEL_ALLOWMODEX) != 0 && !exclusive) {
        return DdrawLevelInvalid;
    }
    if ((window && !window_valid) || (exclusive && !window)) {
        return DdrawLevelInvalid;
    }
    if (exclusive && held_elsewhere) {
        return DdrawLevelExclusiveHeld;
    }
    return DdrawLevelTaken;
}
