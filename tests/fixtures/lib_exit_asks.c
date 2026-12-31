/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows DLL, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DLL that says when its process ends, which none hears of as the session
 * ends, the one's that asked for it neither (app_shell_exit_asks.c).
 */

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);

#define DLL_PROCESS_DETACH 0UL
#define STD_OUTPUT_HANDLE ((unsigned long) (-11))

static const char heard[] = "a library hears that its process ends\r\n";

int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    unsigned long written;

    (void) instance;
    (void) reserved;
    if (reason == DLL_PROCESS_DETACH) {
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), heard, sizeof(heard) - 1, &written, 0);
    }

    return 1;
}

int __stdcall ExitAsksLoaded(void)
{
    return 1;
}
