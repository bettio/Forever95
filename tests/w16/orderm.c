/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* W16ORDM.DLL, which needs W16ORDC.DLL and W16ORDN.DLL, which is not there. */
#include <windows.h>

void FAR PASCAL W16OrdSay(char letter);
void FAR PASCAL W16OrdC(void);
void FAR PASCAL W16OrdN(void);

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    (void) hInstance;
    W16OrdSay('M');

    return 1;
}

void FAR PASCAL __export W16OrdM(void)
{
    W16OrdC();
    W16OrdN();
}

int FAR PASCAL __export WEP(int nExitType)
{
    (void) nExitType;
    W16OrdSay('m');

    return 1;
}
