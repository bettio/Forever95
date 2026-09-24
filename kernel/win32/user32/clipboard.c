/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

/*
 * There is no clipboard yet (PROVISIONAL): it opens and closes, and it is
 * always empty, so a program grays its Paste and finds nothing to paste.
 */
BOOL WINAPI u32_OpenClipboard(DWORD hWndNewOwner)
{
    (void) hWndNewOwner;

    return TRUE;
}

BOOL WINAPI u32_CloseClipboard(void)
{
    return TRUE;
}

BOOL WINAPI u32_IsClipboardFormatAvailable(DWORD format)
{
    (void) format;

    return FALSE;
}

DWORD WINAPI u32_GetClipboardData(DWORD uFormat)
{
    (void) uFormat;

    return 0;
}
