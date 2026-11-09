/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * CONSOLE.EXE, a console's window (ADR-171). The kernel starts one beside
 * each console it shows, attached to that console as its viewer, and it
 * reads the console through the console calls any program makes. Started
 * any other way, it serves no console, and ends at once with exit code 1.
 */

#include "win32.h"

#define EXIT_NO_CONSOLE 1U

void WinMainCRTStartup(void);

void WinMainCRTStartup(void)
{
    HANDLE input = CreateFileA("CONIN$", GENERIC_READ | GENERIC_WRITE,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0);

    if (input == INVALID_HANDLE_VALUE) {
        ExitProcess(EXIT_NO_CONSOLE);
    }
    CloseHandle(input);
    ExitProcess(0);
}
