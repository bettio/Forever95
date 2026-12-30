/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* W16ORDE.DLL, which needs none but the one that all tell. */
#include <windows.h>

void FAR PASCAL W16OrdSay(char letter);

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    (void) hInstance;
    W16OrdSay('E');

    return 1;
}

void FAR PASCAL __export W16OrdE(void)
{
}

int FAR PASCAL __export WEP(int nExitType)
{
    (void) nExitType;
    W16OrdSay('e');

    return 1;
}
