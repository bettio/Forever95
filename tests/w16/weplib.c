/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W16WEPL.DLL, W16WEP's library: its WEP writes a line to the task's output,
 * then calls USER's OpenComm, which the host has not built.
 */
#include <windows.h>

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    (void) hInstance;
    return 1;
}

int FAR PASCAL __export WEP(int nExitType)
{
    static const char line[] = "W16WEPL:wep\r\n";

    (void) nExitType;
    _lwrite(1, line, sizeof(line) - 1);
    return OpenComm("COM1", 1024, 128) >= 0;
}
