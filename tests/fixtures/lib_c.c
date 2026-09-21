/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows DLL, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The DLL at the top of the M18 attach chain. It imports LIBD.DLL, so LIBD has
 * to be attached before this DllMain runs, which records into LIBD.
 */

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);

void __stdcall LibDRecord(unsigned long tag);

#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1

extern const unsigned char __ImageBase[];

volatile unsigned long LibCInstance;

unsigned long __stdcall LibCImageBase(void)
{
    return (unsigned long) __ImageBase;
}

int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    unsigned long written;

    if (reason == DLL_PROCESS_ATTACH) {
        LibCInstance = (unsigned long) instance;
        LibDRecord(reserved != 0 ? 'C' : 'c');
    } else if (reason == DLL_PROCESS_DETACH) {
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), reserved != 0 ? "C" : "c", 1, &written, 0);
    }

    return 1;
}
