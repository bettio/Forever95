/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * MDI is not built, so its calls are traps (ADR-026): a program reaching one
 * ends there, and any APP_EXIT: means it came back as if it had worked. It
 * imports nothing else, not even ExitProcess.
 */

__declspec(dllimport) int __stdcall TranslateMDISysAccel(void *hWndClient, void *lpMsg);

void mainCRTStartup(void)
{
    static unsigned long message[7];

    TranslateMDISysAccel(0, message);
}
