/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows DLL, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The DLL the M18 attach chain ends in. Every DllMain in the chain records
 * its attach here, LIBC's included, so the order they ran in is one sequence
 * the program can read. At detach each one writes its letter, so the order of
 * the detaches is on the program's output line.
 */

__declspec(dllimport) void __stdcall FreeLibraryAndExitThread(void *hLibModule,
                                                              unsigned long dwExitCode);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);

#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1

extern const unsigned char __ImageBase[];

volatile unsigned long LibDSequence[8];
volatile unsigned long LibDSequenceLen;
volatile unsigned long LibDInstance;

void __stdcall LibDRecord(unsigned long tag)
{
    if (LibDSequenceLen < 8) {
        LibDSequence[LibDSequenceLen] = tag;
    }
    LibDSequenceLen++;
}

/* A thread's start: it lets go of this library, whose handle it is given, while it runs its code. */
unsigned long __stdcall LibDLeave(void *library)
{
    FreeLibraryAndExitThread(library, 7);

    return 8;
}

/* Where the linker's own record of the image says it is, to set hinstDLL against. */
unsigned long __stdcall LibDImageBase(void)
{
    return (unsigned long) __ImageBase;
}

/* Upper case when lpReserved is non-NULL, as it is for a DLL loaded with the process. */
int __stdcall DllMain(void *instance, unsigned long reason, void *reserved)
{
    unsigned long written;

    if (reason == DLL_PROCESS_ATTACH) {
        LibDInstance = (unsigned long) instance;
        LibDRecord(reserved != 0 ? 'D' : 'd');
    } else if (reason == DLL_PROCESS_DETACH) {
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), reserved != 0 ? "D" : "d", 1, &written, 0);
    }

    return 1;
}
