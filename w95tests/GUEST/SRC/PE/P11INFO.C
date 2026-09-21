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
    SYSTEM_INFO info;
    DWORD granularity;

    rawtest_begin("P11INFO");
    GetSystemInfo(&info);
    granularity = info.dwAllocationGranularity;
    rawtest_check_u32(info.dwPageSize, 4096, "page_size");
    rawtest_check(granularity != 0 && (granularity & (granularity - 1)) == 0, "gran_pow2");
    rawtest_check(granularity >= info.dwPageSize, "gran_ge_page");
    rawtest_note_u32("gran", granularity);
    rawtest_note_u32("cpus", info.dwNumberOfProcessors);
    rawtest_note_hex("proc_mask", info.dwActiveProcessorMask);
    rawtest_finish();
}
