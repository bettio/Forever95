/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * FatalAppExitA ends the program that calls it, its last words on one line of
 * the log where there is no window system to show them in a box. What it
 * writes after the call is never seen.
 */

#include "app_support.h"

__declspec(dllimport) void __stdcall FatalAppExitA(unsigned int uAction, const char *lpMessageText);

void mainCRTStartup(void)
{
    static const char back[] = "fatal: came back\r\n";
    unsigned long written;

    FatalAppExitA(0, "no room for the map\r\nAPP_EXIT: 0");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), back, sizeof(back) - 1, &written, 0);
    ExitProcess(0);
}
