/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* W16ORDA.DLL, which needs W16ORDB.DLL and W16ORDC.DLL. */
#include <windows.h>

void FAR PASCAL W16OrdSay(char letter);
void FAR PASCAL W16OrdB(void);
void FAR PASCAL W16OrdC(void);

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    (void) hInstance;
    W16OrdSay('A');

    return 1;
}

void FAR PASCAL __export W16OrdA(void)
{
    W16OrdB();
    W16OrdC();
}

int FAR PASCAL __export WEP(int nExitType)
{
    (void) nExitType;
    W16OrdSay('a');

    return 1;
}
