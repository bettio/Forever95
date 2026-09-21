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

static DWORD sum_to(DWORD n)
{
    if (n == 0) {
        return 0;
    }
    return n + sum_to(n - 1);
}

void w95t_entry(void)
{
    unsigned char frame[1024];
    DWORD index;
    DWORD checksum = 0;

    rawtest_begin("P06STACK");
    rawtest_check_u32(sum_to(100), 5050, "recursion");
    for (index = 0; index < sizeof(frame); index++) {
        frame[index] = (unsigned char) (index & 0xFF);
    }
    for (index = 0; index < sizeof(frame); index++) {
        checksum += frame[index];
    }
    rawtest_check_u32(checksum, 130560, "frame_checksum");
    rawtest_finish();
}
