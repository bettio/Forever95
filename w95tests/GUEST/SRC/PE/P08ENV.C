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
    LPSTR block = GetEnvironmentStringsA();
    DWORD entries = 0;
    DWORD with_equals = 0;
    DWORD index = 0;

    rawtest_begin("P08ENV");
    rawtest_check(block != NULL, "not_null");
    if (block != NULL) {
        while (block[index] != '\0') {
            DWORD start = index;
            int has_equals = 0;

            while (block[index] != '\0') {
                if (block[index] == '=' && index > start) {
                    has_equals = 1;
                }
                index++;
            }
            entries++;
            if (has_equals) {
                with_equals++;
            }
            index++;
        }
        FreeEnvironmentStringsA(block);
    }
    rawtest_check(entries >= 1, "has_entries");
    rawtest_check(with_equals >= 1, "has_pair");
    rawtest_note_u32("entries", entries);
    rawtest_finish();
}
