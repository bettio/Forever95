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

#define BSS_SIZE 12411

static unsigned char bss_bytes[BSS_SIZE];
static DWORD bss_word;

void w95t_entry(void)
{
    DWORD index;
    int zeroed = 1;
    int restored = 1;

    rawtest_begin("P04BSS");
    for (index = 0; index < BSS_SIZE; index++) {
        if (bss_bytes[index] != 0) {
            zeroed = 0;
        }
    }
    rawtest_check(zeroed && bss_word == 0, "starts_zero");
    for (index = 0; index < BSS_SIZE; index++) {
        bss_bytes[index] = (unsigned char) ((index * 7) & 0xFF);
    }
    for (index = 0; index < BSS_SIZE; index++) {
        if (bss_bytes[index] != (unsigned char) ((index * 7) & 0xFF)) {
            restored = 0;
        }
    }
    rawtest_check(restored, "readwrite");
    bss_word = 0xABCD1234;
    rawtest_check_u32(bss_word, 0xABCD1234, "word_rw");
    rawtest_note_u32("bytes", BSS_SIZE);
    rawtest_finish();
}
