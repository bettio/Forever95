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
    DWORD *reserved;
    DWORD *committed;
    DWORD *both;
    DWORD index;
    int zeroed = 1;

    rawtest_begin("M01VALL");
    reserved = (DWORD *) VirtualAlloc(NULL, 0x10000, MEM_RESERVE, PAGE_NOACCESS);
    rawtest_check(reserved != NULL, "reserve");
    rawtest_check(((DWORD) reserved & 0xFFFF) == 0, "gran_aligned");

    committed = (DWORD *) VirtualAlloc(reserved, 0x1000, MEM_COMMIT, PAGE_READWRITE);
    rawtest_check(committed == reserved, "commit_at_base");
    rawtest_check(((DWORD) committed & 0xFFF) == 0, "page_aligned");
    for (index = 0; index < 0x1000 / 4; index++) {
        if (committed[index] != 0) {
            zeroed = 0;
        }
    }
    rawtest_check(zeroed, "zero_filled");
    committed[0] = 0xCAFEBABE;
    committed[0x1000 / 4 - 1] = 0x12345678;
    rawtest_check(committed[0] == 0xCAFEBABE && committed[0x1000 / 4 - 1] == 0x12345678, "rw");
    rawtest_check(VirtualFree(reserved, 0, MEM_RELEASE) != 0, "release");

    both = (DWORD *) VirtualAlloc(NULL, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    rawtest_check(both != NULL, "reserve_commit");
    if (both != NULL) {
        both[0] = 0xA5A5A5A5;
        rawtest_check(both[0] == 0xA5A5A5A5, "single_rw");
        VirtualFree(both, 0, MEM_RELEASE);
    }
    rawtest_note_hex("base", (DWORD) reserved);
    rawtest_finish();
}
