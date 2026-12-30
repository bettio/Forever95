/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W16ORDR.DLL, which W16ORDER and its other libraries tell their starts and
 * ends to, a letter each: capitals for a library's entry, small ones for its
 * WEP. In its own, at the program's end, it prints what was told since.
 */
#include <windows.h>

void w16_order_out(LPCSTR text, int length);

static char program[12];
static char told[40];
static char line[80];
static int count;

int w16_lib_main(WORD hInstance);

void FAR PASCAL __export W16OrdSay(char letter)
{
    if (count < sizeof(told) - 1) {
        told[count++] = letter;
        told[count] = '\0';
    }
}

/* What was told since the last time, to the program of that name. */
void FAR PASCAL __export W16OrdTold(LPCSTR name, LPSTR out)
{
    lstrcpy(program, name);
    lstrcpy(out, told);
    told[0] = '\0';
    count = 0;
}

int w16_lib_main(WORD hInstance)
{
    (void) hInstance;
    W16OrdSay('R');

    return 1;
}

int FAR PASCAL __export WEP(int nExitType)
{
    (void) nExitType;
    lstrcpy(line, program);
    lstrcat(line, ":ended|order=");
    lstrcat(line, told);
    lstrcat(line, "\r\n");
    w16_order_out(line, lstrlen(line));

    return 1;
}
