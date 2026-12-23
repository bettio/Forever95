/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A program that sleeps for three seconds and ends, for a boot whose components
 * need some time to show what they do.
 */

#include "app_support.h"

__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

void mainCRTStartup(void)
{
    Sleep(3000);
    ExitProcess(0);
}
