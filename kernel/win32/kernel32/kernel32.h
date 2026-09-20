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
 * generated from KERNEL32_EXPORTS, so a name and the function registered for
 * it cannot drift apart, and a name in neither list fails to link.
 */
#define KERNEL32_EXPORTS(X)                                                                        \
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

#define KERNEL32_STUBS(X)                                                                          \
    X(GetCPInfo)                                                                                   \
    X(GetCommandLineA)                                                                             \
    X(GetVersion)                                                                                  \
    X(RtlUnwind)                                                                                   \
    X(UnhandledExceptionFilter)                                                                    \
    X(GetModuleFileNameA)                                                                          \
    X(GetACP)                                                                                      \
    X(GetOEMCP)                                                                                    \
    X(GetEnvironmentStrings)                                                                       \
    X(GetStartupInfoA)                                                                             \
    X(VirtualFree)                                                                                 \
    X(VirtualAlloc)                                                                                \
    X(GetLastError)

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
   written out by hand: WriteFile removes 20, the other two 4. */
__attribute__((noreturn)) void WINAPI k32_ExitProcess(UINT uExitCode);

DWORD WINAPI k32_GetStdHandle(DWORD nStdHandle);

DWORD WINAPI k32_GetFileType(DWORD hFile);

BOOL WINAPI k32_WriteFile(DWORD hFile, const void *lpBuffer, DWORD nNumberOfBytesToWrite,
                          DWORD *lpNumberOfBytesWritten, void *lpOverlapped);

#ifdef __cplusplus
}
#endif

#endif /* _KERNEL32_H_ */
