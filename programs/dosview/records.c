/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * What the keyboard and the mouse do, for the host's program: a ring of
 * records in the block that both share.
 */
#include "dosview.h"

#include "held_keys.h"

static DosViewBlock *ring;
/* The buttons the host's program was last told of. */
static DWORD buttons;

void records_start(DosViewBlock *block)
{
    ring = block;
}

/* One that finds the ring full is lost, as a full keyboard's key is. */
BOOL records_put(const INPUT_RECORD *record)
{
    DWORD put = ring->put;

    if (put - ring->taken >= DOS_VIEW_RECORDS) {
        return FALSE;
    }
    ring->records[put % DOS_VIEW_RECORDS] = *record;
    DOS_VIEW_FENCE();
    ring->put = put + 1U;

    return TRUE;
}

DWORD records_buttons_in(WPARAM wparam)
{
    return ((wparam & MK_LBUTTON) != 0 ? FROM_LEFT_1ST_BUTTON_PRESSED : 0) |
           ((wparam & MK_RBUTTON) != 0 ? RIGHTMOST_BUTTON_PRESSED : 0);
}

DWORD records_buttons(void)
{
    return buttons;
}

void records_mouse(int x, int y, DWORD now, DWORD flags)
{
    INPUT_RECORD record;

    record.EventType = MOUSE_EVENT;
    record.Event.MouseEvent.dwMousePosition.X = (SHORT) x;
    record.Event.MouseEvent.dwMousePosition.Y = (SHORT) y;
    record.Event.MouseEvent.dwButtonState = now;
    record.Event.MouseEvent.dwControlKeyState = held_keys_state(FALSE);
    record.Event.MouseEvent.dwEventFlags = flags;
    buttons = now;
    (void) records_put(&record);
}

void records_let_go(void)
{
    held_keys_release(records_put);
    if (buttons != 0) {
        records_mouse(0, 0, 0, 0);
    }
}
