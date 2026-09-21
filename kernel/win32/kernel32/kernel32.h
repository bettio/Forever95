/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _KERNEL32_H_
#define _KERNEL32_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "abi.h"

/*
 * The historical Visual C++ 2.0 import set, in the order Matt Pietrek's
 * August 1995 article lists it. All seventeen are registered from the start,
 * whether or not they do anything yet: a program that imports one of them has
 * to load, and then has to fail at the call rather than at load time, which
 * is what the contract calls RESOLVE behaviour. See ADR-026.
 *
 * A name is removed from KERNEL32_STUBS when it acquires a body. The table is
 * generated from KERNEL32_HISTORICAL and KERNEL32_EXTENSIONS, so a name and
 * the function registered for it cannot drift apart, and a name in neither
 * list fails to link.
 */
#define KERNEL32_HISTORICAL(X)                                                                     \
    X(GetCPInfo)                                                                                   \
    X(GetCommandLineA)                                                                             \
    X(GetVersion)                                                                                  \
    X(ExitProcess)                                                                                 \
    X(RtlUnwind)                                                                                   \
    X(UnhandledExceptionFilter)                                                                    \
    X(GetModuleFileNameA)                                                                          \
    X(GetACP)                                                                                      \
    X(GetOEMCP)                                                                                    \
    X(GetEnvironmentStrings)                                                                       \
    X(GetStdHandle)                                                                                \
    X(GetFileType)                                                                                 \
    X(GetStartupInfoA)                                                                             \
    X(VirtualFree)                                                                                 \
    X(VirtualAlloc)                                                                                \
    X(WriteFile)                                                                                   \
    X(GetLastError)

/*
 * Names beyond the historical set, each added with its own milestone or task
 * group and never as a stub: kernel32-api-contract.md section 25 lists the
 * first extensions and the protected-runtime specification's section 21 the
 * later ones, and a program built only against the seventeen never imports
 * them.
 */
#define KERNEL32_EXTENSIONS(X)                                                                     \
    X(ReadFile)                                                                                    \
    X(SetStdHandle)                                                                                \
    X(CloseHandle)                                                                                 \
    X(FlushFileBuffers)                                                                            \
    X(SetFilePointer)                                                                              \
    X(WideCharToMultiByte)                                                                         \
    X(GetModuleHandleA)                                                                            \
    X(GetProcAddress)                                                                              \
    X(LoadLibraryA)                                                                                \
    X(FreeLibrary)                                                                                 \
    X(VirtualProtect)                                                                              \
    X(VirtualQuery)                                                                                \
    X(GetSystemInfo)                                                                               \
    X(GlobalMemoryStatus)

#define KERNEL32_EXPORTS(X) KERNEL32_HISTORICAL(X) KERNEL32_EXTENSIONS(X)

/*
 * RtlUnwind stays here for good. Pretending an unwind succeeded would corrupt
 * the caller's control flow, so a program that reaches it is stopped rather
 * than answered (kernel32-api-contract.md section 23).
 */
#define KERNEL32_STUBS(X) X(RtlUnwind)

/*
 * A stub takes no arguments and never returns, so the byte count it would
 * otherwise have to remove from the stack cannot be got wrong. That is what
 * makes generating all of them from one list safe.
 */
#define KERNEL32_DECLARE_STUB(name) void WINAPI k32_##name(void);

KERNEL32_STUBS(KERNEL32_DECLARE_STUB)

/* Implemented, so declared with the signatures their callers were compiled
   against rather than as generated stubs. The argument bytes each one removes
   follow from the declaration, which is the whole reason the count is never
   written out by hand: WideCharToMultiByte removes 32, WriteFile and
   ReadFile 20, VirtualAlloc, VirtualProtect and
   SetFilePointer 16, VirtualFree and VirtualQuery 12, SetStdHandle and
   GetProcAddress 8, CloseHandle, FlushFileBuffers, GetModuleHandleA,
   LoadLibraryA, FreeLibrary, GetSystemInfo and GlobalMemoryStatus 4. */
__attribute__((noreturn)) void WINAPI k32_ExitProcess(UINT uExitCode);

DWORD WINAPI k32_GetStdHandle(DWORD nStdHandle);

DWORD WINAPI k32_GetFileType(DWORD hFile);

BOOL WINAPI k32_WriteFile(DWORD hFile, const void *lpBuffer, DWORD nNumberOfBytesToWrite,
                          DWORD *lpNumberOfBytesWritten, void *lpOverlapped);

BOOL WINAPI k32_ReadFile(DWORD hFile, void *lpBuffer, DWORD nNumberOfBytesToRead,
                         DWORD *lpNumberOfBytesRead, void *lpOverlapped);

BOOL WINAPI k32_SetStdHandle(DWORD nStdHandle, DWORD hHandle);

BOOL WINAPI k32_CloseHandle(DWORD hObject);

BOOL WINAPI k32_FlushFileBuffers(DWORD hFile);

DWORD WINAPI k32_SetFilePointer(DWORD hFile, LONG lDistanceToMove, LONG *lpDistanceToMoveHigh,
                                DWORD dwMoveMethod);

DWORD WINAPI k32_GetModuleHandleA(const char *lpModuleName);

DWORD WINAPI k32_GetProcAddress(DWORD hModule, const char *lpProcName);

DWORD WINAPI k32_LoadLibraryA(const char *lpLibFileName);

BOOL WINAPI k32_FreeLibrary(DWORD hLibModule);

char *WINAPI k32_GetCommandLineA(void);

char *WINAPI k32_GetEnvironmentStrings(void);

DWORD WINAPI k32_GetModuleFileNameA(DWORD hModule, char *lpFilename, DWORD nSize);

void WINAPI k32_GetStartupInfoA(STARTUPINFOA *lpStartupInfo);

DWORD WINAPI k32_GetVersion(void);

DWORD WINAPI k32_GetLastError(void);

UINT WINAPI k32_GetACP(void);

UINT WINAPI k32_GetOEMCP(void);

BOOL WINAPI k32_GetCPInfo(UINT CodePage, CPINFO *lpCPInfo);

int WINAPI k32_WideCharToMultiByte(UINT CodePage, DWORD dwFlags, const WCHAR *lpWideCharStr,
                                   int cchWideChar, char *lpMultiByteStr, int cbMultiByte,
                                   const char *lpDefaultChar, BOOL *lpUsedDefaultChar);

void *WINAPI k32_VirtualAlloc(void *lpAddress, SIZE_T dwSize, DWORD flAllocationType,
                              DWORD flProtect);

BOOL WINAPI k32_VirtualFree(void *lpAddress, SIZE_T dwSize, DWORD dwFreeType);

BOOL WINAPI k32_VirtualProtect(void *lpAddress, SIZE_T dwSize, DWORD flNewProtect,
                               DWORD *lpflOldProtect);

SIZE_T WINAPI k32_VirtualQuery(const void *lpAddress, MEMORY_BASIC_INFORMATION *lpBuffer,
                               SIZE_T dwLength);

void WINAPI k32_GetSystemInfo(SYSTEM_INFO *lpSystemInfo);

void WINAPI k32_GlobalMemoryStatus(MEMORYSTATUS *lpBuffer);

LONG WINAPI k32_UnhandledExceptionFilter(EXCEPTION_POINTERS *ExceptionInfo);

#ifdef __cplusplus
}
#endif

#endif /* _KERNEL32_H_ */
