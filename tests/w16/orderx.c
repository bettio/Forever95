/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* W16ORDX.DLL, which needs W16ORDY.DLL, as that needs this one. */
#include <windows.h>

void FAR PASCAL W16OrdSay(char letter);
void FAR PASCAL W16OrdY(void);

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    (void) hInstance;
    W16OrdSay('X');

    return 1;
}

void FAR PASCAL __export W16OrdX(void)
{
    static int inside;

    if (!inside) {
        inside = 1;
        W16OrdSay('1');
        W16OrdY();
        inside = 0;
    }
}

int FAR PASCAL __export WEP(int nExitType)
{
    (void) nExitType;
    W16OrdSay('x');

    return 1;
}
