/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * PrestoChangoSelector on a block's own selector: made code to run what was
 * written there, and data again to write more, as a runtime that makes code
 * does; and the block all the same afterwards.
 */
#include "kit.h"

const char w16_name[] = "W16PREST";

WORD sel_rights(WORD selector);

static void turned(const char *tag, WORD selector)
{
    WORD answer = PrestoChangoSelector(selector, selector);

    w16_line(tag);
    w16_dec("same", answer == selector);
    w16_hex("rights", sel_rights(selector), 4);
}

int w16_main(void)
{
    /* MOV AX, 1234h and RETF. */
    static const BYTE code[] = {0xB8, 0x34, 0x12, 0xCB};
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, 64);
    WORD selector = (WORD) ((DWORD) GlobalLock(block) >> 16);
    BYTE FAR *bytes = (BYTE FAR *) MAKELP(selector, 0);
    WORD(FAR * run)(void) = (WORD(FAR *)(void)) MAKELP(selector, 0);
    int index;

    w16_line("block");
    w16_hex("rights", sel_rights(selector), 4);
    w16_flush();
    for (index = 0; index < sizeof(code); index++) {
        bytes[index] = code[index];
    }
    turned("code", selector);
    w16_hex("runs", run(), 4);
    w16_hex("reads", bytes[1], 2);
    w16_flush();
    turned("data", selector);
    bytes[1] = 0x78;
    w16_hex("reads", bytes[1], 2);
    w16_flush();
    turned("again", selector);
    w16_hex("runs", run(), 4);
    w16_flush();
    turned("last", selector);
    w16_flush();
    w16_line("end");
    w16_dec("size", GlobalSize(block) >= 64);
    w16_dec("handle", LOWORD(GlobalHandle(selector)) == (WORD) block);
    GlobalUnlock(block);
    w16_dec("freed", GlobalFree(block) == NULL);
    w16_flush();

    return 0;
}
