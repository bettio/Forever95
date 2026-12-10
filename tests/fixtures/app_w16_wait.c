/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * W16EXEC's 32-bit child: it runs until C:\W16\OUT\GO32.TXT is there, so that
 * W16EXEC asks its usage while it lives (ADR-278).
 */

__declspec(dllimport) unsigned long __stdcall GetFileAttributesA(const char *lpFileName);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define NO_FILE 0xFFFFFFFFUL
#define TRIES 3000

void mainCRTStartup(void);

void mainCRTStartup(void)
{
    int tries;

    for (tries = 0; tries < TRIES && GetFileAttributesA("C:\\W16\\OUT\\GO32.TXT") == NO_FILE;
         tries++) {
        Sleep(10);
    }
    ExitProcess(0);
}
