/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's SysErrorBox, the white box (ADR-294): three buttons, OK the default,
 * Retry chosen by its letter, which answers its slot, 3; then one button,
 * OK, chosen by Enter, which answers 1; then OK alone in the middle slot,
 * which answers 2 though it is the row's only button.
 */
#include "kit.h"

const char w16_name[] = "W16SYSE";

int FAR PASCAL SysErrorBox(LPCSTR text, LPCSTR title, UINT b1, UINT b2, UINT b3);

#define SEB_OK 1
#define SEB_CANCEL 2
#define SEB_RETRY 5
#define SEB_DEFBUTTON 0x8000

int w16_main(void)
{
    int three = SysErrorBox("Three buttons.", "W16SYSE", SEB_OK | SEB_DEFBUTTON, SEB_CANCEL,
                            SEB_RETRY);
    int one = SysErrorBox("One button.", "W16SYSE", SEB_OK, 0, 0);
    int middle = SysErrorBox("The middle slot.", "W16SYSE", 0, SEB_OK, 0);

    w16_line("answers");
    w16_dec("three", three);
    w16_dec("one", one);
    w16_dec("middle", middle);
    w16_flush();
    return 23;
}
