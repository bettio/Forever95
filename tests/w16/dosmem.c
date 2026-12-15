/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GlobalDOSAlloc and GlobalDOSFree (ADR-297): a block's selector reaches all
 * its bytes, its paragraph is not 0, and two blocks' paragraphs do not
 * overlap; a megabyte finds no room in the first; the selector is freed
 * once, and a second free answers it back.
 */
#include "kit.h"

const char w16_name[] = "W16DOSM";

DWORD WINAPI GlobalDOSAlloc(DWORD bytes);
UINT WINAPI GlobalDOSFree(UINT selector);

int w16_main(void)
{
    DWORD first = GlobalDOSAlloc(1000);
    DWORD second = GlobalDOSAlloc(100);
    DWORD megabyte = GlobalDOSAlloc(0x100000L);
    WORD selector = LOWORD(first);
    BYTE FAR *bytes = (BYTE FAR *) MAKELP(selector, 0);
    int same = 1;
    unsigned at;

    for (at = 0; first != 0 && at < 1000; at++) {
        bytes[at] = (BYTE) (at * 7U);
    }
    for (at = 0; first != 0 && at < 1000; at++) {
        same = same && bytes[at] == (BYTE) (at * 7U);
    }
    w16_line("dos");
    w16_dec("first", first != 0);
    w16_dec("paragraph", first != 0 && HIWORD(first) != 0);
    w16_dec("written", first != 0 && same);
    w16_dec("apart", second != 0 && HIWORD(second) >= HIWORD(first) + (1000 + 15) / 16);
    w16_dec("megabyte", megabyte != 0);
    w16_dec("freed", GlobalDOSFree(selector));
    w16_dec("again_same", GlobalDOSFree(selector) == selector);
    w16_dec("second_freed", GlobalDOSFree(LOWORD(second)));
    w16_flush();

    return 26;
}
