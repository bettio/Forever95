/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Imports from a DLL that refuses to attach, so it must never run: the line it
 * would write is what the test rejects.
 */

#include "app_support.h"

unsigned long __stdcall LibFNothing(void);

void mainCRTStartup(void)
{
    unsigned long written;

    LibFNothing();
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), "RAN\r\n", 5, &written, 0);
    ExitProcess(0);
}
