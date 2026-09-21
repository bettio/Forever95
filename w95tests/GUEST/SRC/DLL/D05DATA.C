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

__declspec(dllimport) extern DWORD D05Value;

void w95t_entry(void)
{
    rawtest_begin("D05DATA");
    rawtest_check_u32(D05Value, 0x0D05DA7A, "initial");
    D05Value = 0xFEEDFACE;
    rawtest_check_u32(D05Value, 0xFEEDFACE, "writeback");
    rawtest_note_hex("addr", (DWORD) &D05Value);
    rawtest_finish();
}
