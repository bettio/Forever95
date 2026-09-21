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
    HANDLE heap = GetProcessHeap();
    unsigned char *first;
    unsigned char *grown;
    DWORD index;
    int preserved = 1;

    rawtest_begin("M05HEAP");
    rawtest_check(heap != NULL, "process_heap");
    first = (unsigned char *) HeapAlloc(heap, 0, 100);
    rawtest_check(first != NULL, "alloc");
    if (first != NULL) {
        for (index = 0; index < 100; index++) {
            first[index] = (unsigned char) (index & 0xFF);
        }
        grown = (unsigned char *) HeapReAlloc(heap, 0, first, 200);
        rawtest_check(grown != NULL, "realloc");
        if (grown != NULL) {
            for (index = 0; index < 100; index++) {
                if (grown[index] != (unsigned char) (index & 0xFF)) {
                    preserved = 0;
                }
            }
            rawtest_check(preserved, "preserved");
            grown[199] = 0x99;
            rawtest_check_u32(grown[199], 0x99, "tail_rw");
            rawtest_check(HeapFree(heap, 0, grown) != 0, "free");
        }
    }
    rawtest_finish();
}
