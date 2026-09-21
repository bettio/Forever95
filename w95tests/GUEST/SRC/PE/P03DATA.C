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

static DWORD data_word = 0x12345678;
static char data_string[] = "FOREVER95-DATA";
static DWORD data_table[4] = {10, 20, 30, 40};
static DWORD *data_pointer = &data_word;

void w95t_entry(void)
{
    DWORD sum = data_table[0] + data_table[1] + data_table[2] + data_table[3];

    rawtest_begin("P03DATA");
    rawtest_check_u32(data_word, 0x12345678, "word");
    rawtest_check(data_string[0] == 'F' && data_string[13] == 'A' && data_string[14] == '\0',
                  "string");
    rawtest_check_u32(sum, 100, "table_sum");
    rawtest_check(data_pointer == &data_word && *data_pointer == 0x12345678, "pointer");
    data_word = 0xDEADBEEF;
    rawtest_check_u32(*data_pointer, 0xDEADBEEF, "writeback");
    rawtest_note_hex("word_addr", (DWORD) &data_word);
    rawtest_finish();
}
