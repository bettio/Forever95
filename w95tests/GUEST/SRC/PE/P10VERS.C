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
    DWORD version = GetVersion();
    DWORD major = version & 0xFF;
    DWORD minor = (version >> 8) & 0xFF;

    rawtest_begin("P10VERS");
    rawtest_check(version != 0, "nonzero");
    rawtest_check(major >= 3, "major_range");
    rawtest_note_hex("raw", version);
    rawtest_note_u32("major", major);
    rawtest_note_u32("minor", minor);
    rawtest_finish();
}
