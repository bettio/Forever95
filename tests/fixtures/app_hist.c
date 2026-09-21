/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The M13 program: an image whose import table is the seventeen names the
 * Visual C++ 2.0 runtime imports for an empty main(), and nothing else. It is a
 * stand-in built with a modern toolchain, and proves only that the set
 * resolves; whether a real Visual C++ 2.0 binary runs is M14's question and
 * needs a real one.
 *
 * Every entry is read out of the IAT, so the linker has to keep all seventeen,
 * and none of them is called except ExitProcess. RtlUnwind in particular must
 * resolve and must never be reached.
 */

__declspec(dllimport) int __stdcall GetCPInfo(unsigned int CodePage, void *lpCPInfo);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetVersion(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void __stdcall RtlUnwind(void *TargetFrame, void *TargetIp,
                                               void *ExceptionRecord, void *ReturnValue);
__declspec(dllimport) long __stdcall UnhandledExceptionFilter(void *ExceptionInfo);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) unsigned int __stdcall GetACP(void);
__declspec(dllimport) unsigned int __stdcall GetOEMCP(void);
__declspec(dllimport) char *__stdcall GetEnvironmentStrings(void);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) unsigned long __stdcall GetFileType(void *hFile);
__declspec(dllimport) void __stdcall GetStartupInfoA(void *lpStartupInfo);
__declspec(dllimport) int __stdcall VirtualFree(void *lpAddress, unsigned long dwSize,
                                                unsigned long dwFreeType);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);

#define IMPORTS 17

/* Volatile, so the reads cannot be discarded as having no effect. */
static void *volatile resolved[IMPORTS];

/*
 * Nonzero and all different: seventeen names bound to fewer than seventeen
 * functions would mean the registry had pointed two of them at one body.
 */
static int all_distinct(void)
{
    for (int index = 0; index < IMPORTS; index++) {
        if (resolved[index] == 0) {
            return 0;
        }

        for (int other = 0; other < index; other++) {
            if (resolved[other] == resolved[index]) {
                return 0;
            }
        }
    }

    return 1;
}

void mainCRTStartup(void)
{
    resolved[0] = (void *) GetCPInfo;
    resolved[1] = (void *) GetCommandLineA;
    resolved[2] = (void *) GetVersion;
    resolved[3] = (void *) ExitProcess;
    resolved[4] = (void *) RtlUnwind;
    resolved[5] = (void *) UnhandledExceptionFilter;
    resolved[6] = (void *) GetModuleFileNameA;
    resolved[7] = (void *) GetACP;
    resolved[8] = (void *) GetOEMCP;
    resolved[9] = (void *) GetEnvironmentStrings;
    resolved[10] = (void *) GetStdHandle;
    resolved[11] = (void *) GetFileType;
    resolved[12] = (void *) GetStartupInfoA;
    resolved[13] = (void *) VirtualFree;
    resolved[14] = (void *) VirtualAlloc;
    resolved[15] = (void *) WriteFile;
    resolved[16] = (void *) GetLastError;

    ExitProcess(all_distinct() ? 0 : 1);
}
