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

void w95t_entry(void)
{
    DWORD *memory;

    rawtest_begin("M02VFREE");
    memory = (DWORD *) VirtualAlloc(NULL, 0x2000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    rawtest_check(memory != NULL, "alloc");
    if (memory != NULL) {
        memory[0] = 0x11223344;
        memory[0x2000 / 4 - 1] = 0x55667788;
        rawtest_check(VirtualFree(memory, 0x2000, MEM_DECOMMIT) != 0, "decommit");
        rawtest_check(VirtualFree(memory, 0, MEM_RELEASE) != 0, "release");
    }
    rawtest_finish();
}
