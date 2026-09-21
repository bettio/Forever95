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
    DWORD *page;
    DWORD old = 0;

    rawtest_begin("M03VPROT");
    page = (DWORD *) VirtualAlloc(NULL, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    rawtest_check(page != NULL, "alloc");
    if (page != NULL) {
        page[0] = 0x1234ABCD;
        rawtest_check(VirtualProtect(page, 0x1000, PAGE_READONLY, &old) != 0, "to_readonly");
        rawtest_check_u32(old, PAGE_READWRITE, "old_was_rw");
        rawtest_check_u32(page[0], 0x1234ABCD, "still_readable");
        rawtest_check(VirtualProtect(page, 0x1000, PAGE_READWRITE, &old) != 0, "restore");
        rawtest_check_u32(old, PAGE_READONLY, "old_was_ro");
        VirtualFree(page, 0, MEM_RELEASE);
    }
    rawtest_finish();
}
