/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's code, not kernel code. It is
 * built by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

/*
 * The mouse's wheel for the controls our programs and DLLs draw themselves
 * (ADR-634), which do with it what Windows NT 4.0's COMCTL32 does.
 * Introduced in Windows NT 4.0; not in Windows 95.
 */

#ifndef WHEEL_H
#define WHEEL_H

#include "win32.h"

#define WM_MOUSEWHEEL 0x020AU
/* A notch, of which a turn may be several or a part. */
#define WHEEL_DELTA 120

/* Whether a control leaves a turn to its parent: with Shift or Ctrl held it does. */
static inline BOOL wheel_is_the_parents(WPARAM wparam)
{
    return (wparam & (MK_SHIFT | MK_CONTROL)) != 0;
}

/*
 * The notches a turn makes with what the ones before it left over in @p left,
 * counted the way a scroll bar goes: below 0 away from the hand.
 */
static inline int wheel_notches(WPARAM wparam, int *left)
{
    int sum = *left - (short) (wparam >> 16);

    *left = sum % WHEEL_DELTA;

    return sum / WHEEL_DELTA;
}

#endif
