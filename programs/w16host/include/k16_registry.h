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
    X(132, GETWINFLAGS, W16Pascal, 0, k16_GetWinFlags)

#endif /* _W16HOST_K16_REGISTRY_H_ */
