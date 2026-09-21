/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#include "RAWTEST.H"

typedef DWORD(WINAPI *D06GetAttachProc)(void);
typedef void(WINAPI *D06ArmDetachProc)(DWORD *);

void w95t_entry(void)
{
    HMODULE library;
    D06GetAttachProc get_attach;
    D06ArmDetachProc arm_detach;
    DWORD detached = 0;

    rawtest_begin("D06ATCH");
    library = LoadLibraryA("D06LIB.DLL");
    rawtest_check(library != NULL, "load");
    if (library != NULL) {
        get_attach = (D06GetAttachProc) GetProcAddress(library, "D06GetAttach");
        arm_detach = (D06ArmDetachProc) GetProcAddress(library, "D06ArmDetach");
        rawtest_check(get_attach != NULL && arm_detach != NULL, "resolve");
        if (get_attach != NULL && arm_detach != NULL) {
            rawtest_check_u32(get_attach(), 1, "attach_once");
            arm_detach(&detached);
        }
        rawtest_check(FreeLibrary(library) != 0, "free");
        rawtest_check_u32(detached, 0xDE7AC4ED, "detach_fired");
    }
    rawtest_finish();
}
