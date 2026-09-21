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
    HGLOBAL fixed;
    HGLOBAL moveable;
    unsigned char *fixed_ptr;
    unsigned char *moveable_ptr;

    rawtest_begin("M07GLOB");
    fixed = GlobalAlloc(GMEM_FIXED, 128);
    rawtest_check(fixed != NULL, "alloc_fixed");
    fixed_ptr = (unsigned char *) GlobalLock(fixed);
    rawtest_check(fixed_ptr != NULL, "lock_fixed");
    if (fixed_ptr != NULL) {
        fixed_ptr[0] = 0x5A;
        fixed_ptr[127] = 0xA5;
        rawtest_check(fixed_ptr[0] == 0x5A && fixed_ptr[127] == 0xA5, "rw_fixed");
        GlobalUnlock(fixed);
    }
    moveable = GlobalAlloc(GMEM_MOVEABLE, 128);
    rawtest_check(moveable != NULL, "alloc_moveable");
    moveable_ptr = (unsigned char *) GlobalLock(moveable);
    rawtest_check(moveable_ptr != NULL, "lock_moveable");
    if (moveable_ptr != NULL) {
        moveable_ptr[0] = 0x3C;
        rawtest_check_u32(moveable_ptr[0], 0x3C, "rw_moveable");
        GlobalUnlock(moveable);
    }
    rawtest_check(GlobalFree(fixed) == NULL, "free_fixed");
    rawtest_check(GlobalFree(moveable) == NULL, "free_moveable");
    rawtest_finish();
}
