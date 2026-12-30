/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* W16ORDY.DLL, which needs W16ORDX.DLL, as that needs this one. */
#include <windows.h>

void FAR PASCAL W16OrdSay(char letter);
void FAR PASCAL W16OrdX(void);

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    (void) hInstance;
    W16OrdSay('Y');

    return 1;
}

void FAR PASCAL __export W16OrdY(void)
{
    static int inside;

    if (!inside) {
        inside = 1;
        W16OrdSay('2');
        W16OrdX();
        inside = 0;
    }
}

int FAR PASCAL __export WEP(int nExitType)
{
    (void) nExitType;
    W16OrdSay('y');

    return 1;
}
