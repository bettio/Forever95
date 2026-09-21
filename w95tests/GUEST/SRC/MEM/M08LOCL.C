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
    HLOCAL block;
    unsigned char *pointer;

    rawtest_begin("M08LOCL");
    block = LocalAlloc(LMEM_FIXED, 64);
    rawtest_check(block != NULL, "alloc");
    pointer = (unsigned char *) block;
    if (pointer != NULL) {
        pointer[0] = 0x77;
        pointer[63] = 0x88;
        rawtest_check(pointer[0] == 0x77 && pointer[63] == 0x88, "rw");
    }
    rawtest_check(LocalFree(block) == NULL, "free");
    rawtest_finish();
}
