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
    MEMORYSTATUS status;

    rawtest_begin("M09MEMST");
    status.dwLength = sizeof(status);
    GlobalMemoryStatus(&status);
    rawtest_check(status.dwMemoryLoad <= 100, "load_range");
    rawtest_check(status.dwTotalPhys != 0, "total_nonzero");
    rawtest_check(status.dwAvailPhys <= status.dwTotalPhys, "avail_le_total");
    rawtest_note_u32("load", status.dwMemoryLoad);
    rawtest_note_u32("total_kb", status.dwTotalPhys / 1024);
    rawtest_note_u32("avail_kb", status.dwAvailPhys / 1024);
    rawtest_finish();
}
