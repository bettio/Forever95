/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 */

/*
 * Says whether the processor that runs it has CPUID, by the flag that a program
 * can change only where it is there. PCs have had it since the Pentium; an
 * engine's processor is a 486 without it (ADR-950), so this tells which of the
 * two is at work, as CPU.COM and CPU16.EXE do for their kinds of programs. It
 * ends with 1 where CPUID is there, else with 0. With BOX it says so in a box
 * as well.
 */

__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
#ifdef BOX
__declspec(dllimport) int __stdcall MessageBoxA(void *hWnd, const char *lpText,
                                                const char *lpCaption, unsigned int uType);
#endif

#define STD_OUTPUT_HANDLE ((unsigned long) -11)
#define FLAG_ID 0x00200000UL

static const char has[] = "This processor has CPUID.\r\n";
static const char has_not[] = "This processor has no CPUID, as a 486.\r\n";

static int has_cpuid(void)
{
    unsigned long before;
    unsigned long after;

    __asm__ __volatile__("pushfl\n\t"
                         "popl %0\n\t"
                         "movl %0, %1\n\t"
                         "xorl %2, %1\n\t"
                         "pushl %1\n\t"
                         "popfl\n\t"
                         "pushfl\n\t"
                         "popl %1\n\t"
                         "pushl %0\n\t"
                         "popfl"
                         : "=&r"(before), "=&r"(after)
                         : "i"(FLAG_ID)
                         : "cc");

    return ((before ^ after) & FLAG_ID) != 0;
}

void mainCRTStartup(void)
{
    unsigned long written = 0;
    int there = has_cpuid();

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), there ? has : has_not,
              there ? sizeof(has) - 1 : sizeof(has_not) - 1, &written, 0);
#ifdef BOX
    MessageBoxA(0, there ? has : has_not, "CPU32", 0);
#endif
    ExitProcess(there);
}
