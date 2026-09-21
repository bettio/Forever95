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

static const DWORD ro_table[4] = {0x11111111, 0x22222222, 0x33333333, 0x44444444};
static const char ro_string[] = "READ-ONLY-95";

void w95t_entry(void)
{
    rawtest_begin("P05RDATA");
    rawtest_check_u32(ro_table[0] ^ ro_table[3], 0x55555555, "table");
    rawtest_check(ro_string[0] == 'R' && ro_string[11] == '5' && ro_string[12] == '\0', "string");
    rawtest_note_hex("table_addr", (DWORD) ro_table);
    rawtest_finish();
}
