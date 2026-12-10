/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W16DLL.DLL, the 16-bit library W16USE runs: its entry keeps the instance
 * it was given, its exports answer from its own data segment, and WEP
 * counts its calls in a profile W16USE reads back.
 */
#include <windows.h>

static WORD instance;
static WORD calls;

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    instance = hInstance;
    calls = 0;
    return 1;
}

/* Its arguments' sum and its own calls, in DX:AX, from its data segment. */
DWORD FAR PASCAL __export W16Add(WORD a, WORD b)
{
    calls++;
    return MAKELONG(a + b, calls);
}

/* The instance LibEntry was given. */
WORD FAR PASCAL __export W16Instance(void)
{
    return instance;
}

/* At the last FreeLibrary, the system code it was given into W16USE's profile. */
int FAR PASCAL __export WEP(int nExitType)
{
    static char text[] = "0";

    text[0] = (char) ('0' + nExitType);
    WritePrivateProfileString("wep", "type", text, "C:\\W16\\OUT\\WEP.INI");
    return 1;
}
