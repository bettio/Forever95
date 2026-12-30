/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* W16ORDD.DLL, which needs W16ORDC.DLL and W16ORDE.DLL, neither of which needs the other. */
#include <windows.h>

void FAR PASCAL W16OrdSay(char letter);
void FAR PASCAL W16OrdC(void);
void FAR PASCAL W16OrdE(void);

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    (void) hInstance;
    W16OrdSay('D');

    return 1;
}

void FAR PASCAL __export W16OrdD(void)
{
    W16OrdC();
    W16OrdE();
}

int FAR PASCAL __export WEP(int nExitType)
{
    (void) nExitType;
    W16OrdSay('d');

    return 1;
}
