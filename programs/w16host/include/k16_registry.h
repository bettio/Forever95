/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's built entries, in ordinal order: the ordinal, Windows 95's name
 * for it, how it is called, the bytes a Pascal callee drops, and its handler.
 * Every line names an export of Windows 95's KRNL386.EXE at its ordinal,
 * which host.w16_modules holds it to, so nothing Windows 95 lacks is built.
 */
#ifndef _W16HOST_K16_REGISTRY_H_
#define _W16HOST_K16_REGISTRY_H_

#define W16_KERNEL_ENTRIES(X)                                                                      \
    X(3, GETVERSION, W16Pascal, 0, k16_GetVersion)                                                 \
    X(4, LOCALINIT, W16Pascal, 6, k16_LocalInit)                                                   \
    X(5, LOCALALLOC, W16Pascal, 4, k16_LocalAlloc)                                                 \
    X(6, LOCALREALLOC, W16Pascal, 6, k16_LocalReAlloc)                                             \
    X(7, LOCALFREE, W16Pascal, 2, k16_LocalFree)                                                   \
    X(8, LOCALLOCK, W16Pascal, 2, k16_LocalLock)                                                   \
    X(9, LOCALUNLOCK, W16Pascal, 2, k16_LocalUnlock)                                               \
    X(10, LOCALSIZE, W16Pascal, 2, k16_LocalSize)                                                  \
    X(11, LOCALHANDLE, W16Pascal, 2, k16_LocalHandle)                                              \
    X(12, LOCALFLAGS, W16Pascal, 2, k16_LocalFlags)                                                \
    X(13, LOCALCOMPACT, W16Pascal, 2, k16_LocalCompact)                                            \
    X(15, GLOBALALLOC, W16Pascal, 6, k16_GlobalAlloc)                                              \
    X(16, GLOBALREALLOC, W16Pascal, 8, k16_GlobalReAlloc)                                          \
    X(17, GLOBALFREE, W16Pascal, 2, k16_GlobalFree)                                                \
    X(18, GLOBALLOCK, W16Pascal, 2, k16_GlobalLock)                                                \
    X(19, GLOBALUNLOCK, W16Pascal, 2, k16_GlobalUnlock)                                            \
    X(20, GLOBALSIZE, W16Pascal, 2, k16_GlobalSize)                                                \
    X(21, GLOBALHANDLE, W16Pascal, 2, k16_GlobalHandle)                                            \
    X(22, GLOBALFLAGS, W16Pascal, 2, k16_GlobalFlags)                                              \
    X(23, LOCKSEGMENT, W16Pascal, 2, k16_LockSegment)                                              \
    X(24, UNLOCKSEGMENT, W16Pascal, 2, k16_UnlockSegment)                                          \
    X(25, GLOBALCOMPACT, W16Pascal, 4, k16_GlobalCompact)                                          \
    X(30, WAITEVENT, W16Pascal, 2, k16_WaitEvent)                                                  \
    X(36, GETCURRENTTASK, W16Pascal, 0, k16_GetCurrentTask)                                        \
    X(37, GETCURRENTPDB, W16Pascal, 0, k16_GetCurrentPDB)                                          \
    X(47, GETMODULEHANDLE, W16Pascal, 4, k16_GetModuleHandle)                                      \
    X(48, GETMODULEUSAGE, W16Pascal, 2, k16_GetModuleUsage)                                        \
    X(49, GETMODULEFILENAME, W16Pascal, 8, k16_GetModuleFileName)                                  \
    X(90, LSTRLEN, W16Pascal, 4, k16_lstrlen)                                                      \
    X(91, INITTASK, W16Register, 0, k16_InitTask)                                                  \
    X(102, DOS3CALL, W16Register, 0, k16_DOS3Call)                                                 \
    X(131, GETDOSENVIRONMENT, W16Pascal, 0, k16_GetDOSEnvironment)                                 \
    X(132, GETWINFLAGS, W16Pascal, 0, k16_GetWinFlags)                                             \
    X(169, GETFREESPACE, W16Pascal, 2, k16_GetFreeSpace)

#endif /* _W16HOST_K16_REGISTRY_H_ */
