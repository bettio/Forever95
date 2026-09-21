/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* A visual-only fixture: a modal message box cannot be judged unattended, so it
 * is not on the automatic list. It exits 0 if OK was chosen, 1 otherwise. */

void w95t_entry(void)
{
    int choice = MessageBoxA(NULL, "W95T U08MSG: click OK or Cancel to continue.", "U08MSG",
                             MB_OKCANCEL);

    ExitProcess(choice == IDOK ? 0 : 1);
}
